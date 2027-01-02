<?php /*

   PWNC Web Platform
   Copyright © 2026–present Patrick Heyer
   https://pwnc.it

   This software is subject to the included license.
   Please see /LICENSE.md for full details.

*/

namespace cms;

//==================================================================================================
//   AGENT BUDGET CLASS
//==================================================================================================

class agent_budget
{

//properties
//--------------------------------------------------------------------------------------------------

    private $path   = "";   //file path
    private $user   = NULL; //username
    private $id     = NULL; //context id
    private $budget = NULL; //budget of account
    private $hfile  = NULL; //file handle
    private $list   = [];   //entries by callback

    //constants
    const COST    = ["input"  => 0.2,  //input token
                     "cache"  => 0.02, //cache token
                     "output" => 1];   //output token
    const MINIMUM = 10000;             //minimum call and reserve budget

//constructor
//--------------------------------------------------------------------------------------------------

    function __construct($path,
                         $user = NULL,
                         $id   = NULL)
    {
        $this->path = "$path.budget";
        $this->user = $user;
        $this->id   = $id;

        //retrieve budget of account
        $this->budget = (int)(new data("#system/permission"))->get("user.$user", "budget") ?: NULL;
    }

//--------------------------------------------------------------------------------------------------
//   ENTRY
//--------------------------------------------------------------------------------------------------

    function get($callback)
    {
        $this->open(FALSE);
        return $this->list[json_encode($callback)] ?? NULL;
    }

//--------------------------------------------------------------------------------------------------

    function set($callback,
                 $entry = NULL)
    {
        if (! $this->open($entry !== NULL)) return; //no file

        //set or remove entry
        $key = json_encode($callback);
        if ($entry !== NULL) $this->list[$key] = $entry;
        else                 unset($this->list[$key]);

        //write file
        $buffer = json_encode($this->list);
        rewind($this->hfile);
        fwrite($this->hfile, $buffer);
        ftruncate($this->hfile, strlen($buffer));
    }

//--------------------------------------------------------------------------------------------------

    static function key($type,
                        $user,
                        $id)
    {
        return json_encode(["type" => $type, "user" => $user, "id" => $id]);
    }

//--------------------------------------------------------------------------------------------------

    private static function caller($callback)
    {
        $path = agent_path($callback["owner"], $callback["user"], $callback["id"]);
        return new agent_budget($path, $callback["user"], $callback["id"]);
    }

//--------------------------------------------------------------------------------------------------
//   CREDIT
//--------------------------------------------------------------------------------------------------

    function add($callback,
                 $value  = NULL,
                 $notify = NULL)
    {
        //lock file
        if ($value !== NULL) $this->open();

        $entry    = ["notify" => $notify] + ($this->get($callback) ?? []);
        $overflow = 0;

        //add value up to cap
        if (($value !== NULL) || isset($entry["available"], $this->budget))
        {
            $available          = $entry["available"] ?? 0;
            $add                = $this->cap($available, $value ?? PHP_INT_MAX);
            $entry["available"] = $available + $add;
            $overflow           = ($value === NULL) ? NULL : $value - $add; //NULL -> unlimited
        }

        //unlimited
        else
        {
            $entry = empty($entry["call"]) ? NULL : ["available" => NULL] + $entry;
        };

        if ($entry || $this->hfile) $this->set($callback, $entry);
        $this->close();

        //no overflow or no calling agent
        if (($overflow === 0) || ! is_array($callback)) return;

        //pass overflow to caller
        self::caller($callback)->credit(
            $callback["origin"] ?? NULL, $this->user, $callback["call_id"] ?? $this->id,
            ["available" => $overflow, "value" => (int)$overflow], FALSE);
    }

//--------------------------------------------------------------------------------------------------

    function add_max($callback,
                     $value = NULL)
    {
        $available = $this->get($callback)["available"] ?? 0;
        $this->close();

        $value = (int)$value ?: $this->budget;
        return ($value === NULL) ? NULL : $this->cap($available, $value);
    }

//--------------------------------------------------------------------------------------------------

    private function cap($available,
                         $value)
    {
        //fitting part of value
        return max(0, min($value, ($this->budget ?? PHP_INT_MAX) - $available));
    }

//--------------------------------------------------------------------------------------------------

    function deduct($callback,
                    $usage)
    {
        $entry = $this->get($callback);
        if (isset($entry["available"]))
        {
            //calculate cost
            $cost = 0;
            foreach (self::COST AS $key => $value)
                $cost += ($usage[$key] ?? 0) * $value;
            $cost = (int)$cost;

            //deduct cost
            $entry["available"] = max(0, $entry["available"] - $cost);
            $entry["used"]      = ($entry["used"] ?? 0) + $cost;
            $this->set($callback, $entry);
        };

        $this->close();
    }

//--------------------------------------------------------------------------------------------------

    function grant($callback,
                   $user,
                   $id,
                   $value = NULL)
    {
        //lock file
        $this->open();

        $entry     = $this->get($callback) ?? [];
        $available = $entry["available"] ?? NULL;
        $limit     = NULL;

        //not enough budget
        if (($available !== NULL) && ($value > 0) && ($available - $value < self::MINIMUM))
        {
            $limit = $available - self::MINIMUM;
        }

        //deduct value and register call
        else
        {
            if ($available !== NULL) $entry["available"] -= $value;
            $key = self::key(($value !== NULL) ? "agent" : "user", $user, $id);
            $entry["call"][$key] = ($entry["call"][$key] ?? 0) + (int)$value;
            $this->set($callback, $entry);
        };

        $this->close();
        return $limit;
    }

//--------------------------------------------------------------------------------------------------

    function refund($callback)
    {
        $entry = $this->get($callback) ?? ["available" => NULL]; //no entry

        //pending call
        if (! empty($entry["call"])) { $this->close(); return NULL; };

        //clear budget
        if (isset($entry["available"])) $this->set($callback, ["available" => 0] + $entry);

        $this->close();

        //retrieve value paid by caller
        if (is_array($callback))
        {
            $key            = self::key("agent", $this->user, $callback["call_id"] ?? $this->id);
            $caller         = self::caller($callback);
            $entry["value"] = $caller->get($callback["origin"] ?? NULL)["call"][$key] ?? 0;
            $caller->close();
        };

        return $entry;
    }

//--------------------------------------------------------------------------------------------------

    function credit($callback,
                    $user,
                    $id,
                    $refund = NULL,
                    $final  = TRUE)
    {
        $cost = NULL;

        if ($entry = $this->get($callback))
        {
            //calculate cost and remove value from call
            $key = self::key($refund ? "agent" : "user", $user, $id);
            if (isset($entry["call"][$key]))
            {
                $value = $refund["value"] ?? $entry["call"][$key];
                $cost  = max(0, $value - ($refund["available"] ?? 0));
                $entry["call"][$key] -= $value;
                if ($final && ! $entry["call"][$key]) unset($entry["call"][$key]); //no further call
            };

            $this->set($callback, $entry);

            //add refund unless caller unlimited
            $value  = $refund ? ($refund["available"] ?? NULL) : 0;
            $notify = $refund["notify"] ?? $entry["notify"] ?? NULL;
            $this->add($callback, isset($entry["available"]) ? $value : NULL, $notify);
        };

        $this->close();
        return $cost;
    }

//--------------------------------------------------------------------------------------------------

    function display($callback,
                     $cost = NULL)
    {
        $entry = $this->get($callback);
        $used  = $cost ?? $entry["used"] ?? 0;

        //reset used credits
        if (($cost === NULL) && $used) $this->set($callback, ["used" => 0] + $entry);
        $this->close();

        if (! isset($entry["available"])) return ""; //unlimited
        return "Budget: " . number_format($entry["available"]) . " CR" .
               ($used ? " (-" . number_format($used) . " CR)" : "");
    }

//--------------------------------------------------------------------------------------------------
//   FILE
//--------------------------------------------------------------------------------------------------

    private function open($create = TRUE)
    {
        if ($this->hfile !== NULL)               return TRUE;  //already open
        if (! $create && ! is_file($this->path)) return FALSE; //not found

        //open file
        $hfile = fopen($this->path, "c+b");
        if ($hfile === FALSE) return FALSE;

        //lock file
        flock($hfile, LOCK_EX);
        $this->hfile = $hfile;

        //read entries
        $list       = json_decode(stream_get_contents($hfile), TRUE);
        $this->list = is_array($list) ? $list : [];

        return TRUE;
    }

//--------------------------------------------------------------------------------------------------

    function close()
    {
        if ($this->hfile === NULL) return;

        fclose($this->hfile);
        $this->hfile = NULL;
        $this->list  = [];
    }

//--------------------------------------------------------------------------------------------------

    function delete()
    {
        if (! $this->open(FALSE)) return []; //no file

        //collect entries with callback
        $list = [];
        foreach ($this->list AS $key => $entry)
            $list[] = ["callback" => json_decode($key, TRUE)] + $entry;

        //clear file for processes waiting on lock
        ftruncate($this->hfile, 0);
        $this->close();
        unlink($this->path);

        return $list;
    }
};