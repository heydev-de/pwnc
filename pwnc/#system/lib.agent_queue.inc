<?php /*

   PWNC Web Platform
   Copyright © 2026–present Patrick Heyer
   https://pwnc.it

   This software is subject to the included license.
   Please see /LICENSE.md for full details.

*/

namespace cms;

//==================================================================================================
//   AGENT QUEUE CLASS
//==================================================================================================

class agent_queue
{

//properties
//--------------------------------------------------------------------------------------------------

    private $path  = "";   //queue file
    private $hfile = NULL; //file handle
    private $lock  = 0;    //lock mode
    private $done  = [];   //consumed entries

//constructor
//--------------------------------------------------------------------------------------------------

    function __construct($dir,
                         $id)
    {
        $this->path = "$dir$id.queue";
    }

//--------------------------------------------------------------------------------------------------
//   TURN
//--------------------------------------------------------------------------------------------------

    function turn_open($callback)
    {
        return $this->append([["callback" => $callback]]);
    }

//--------------------------------------------------------------------------------------------------

    function turn_get($readonly = FALSE)
    {
        if (! is_file($this->path)) return NULL; //no turn

        $hfile = $this->open($readonly);
        if ($hfile === FALSE) return FALSE;

        $callback = FALSE; //no turn
        $entry    = [];
        $cut      = NULL;  //start of incomplete last line

        //read file
        rewind($hfile);
        for ($offset = 0; ($line = fgets($hfile)) !== FALSE; $offset += strlen($line))
        {
            //incomplete last line
            if (! str_ends_with($line, "\n")) { $cut = $offset; break; };

            if ($line[0] === "-") continue; //consumed entry

            //decode entry
            $json = json_decode($line, TRUE);
            if (! is_array($json)) return FALSE; //corrupted

            //entry line
            if (isset($json["id"]))
            {
                $json["option"]["queue"] = $json["id"];   //entry id in context
                $entry[] = $json + ["offset" => $offset]; //file offset
                continue;
            };

            //header line
            $callback = $json["callback"] ?? NULL;
        };

        //cut incomplete last line
        if (! $readonly && ($cut !== NULL)) ftruncate($hfile, $cut);

        return ($callback !== FALSE) ? ["callback" => $callback, "entry" => $entry] : NULL;
    }

//--------------------------------------------------------------------------------------------------
//   ENTRIES
//--------------------------------------------------------------------------------------------------

    function entry_add($callback,
                       $list)
    {
        return $this->append(
            array_map(
                fn($entry) =>
                    ["id"       => unique_id(),
                     "time"     => time(),
                     "callback" => $callback,
                     "data"     => $entry[0],
                     "type"     => $entry[1],
                     "option"   => $entry[2]],
                $list));
    }

//--------------------------------------------------------------------------------------------------

    function entry_remove($entry)
    {
        //mark entry line
        $hfile = $this->open();
        fseek($hfile, $entry["offset"]);
        fwrite($hfile, "-");
    }

//--------------------------------------------------------------------------------------------------

    function entry_consume($entry)
    {
        $this->entry_remove($entry);
        $this->done_set($entry["id"]);
    }

//--------------------------------------------------------------------------------------------------
//   DONE
//--------------------------------------------------------------------------------------------------

    function done_get($id)
    {
        return isset($this->done[$id]);
    }

//--------------------------------------------------------------------------------------------------

    function done_set($id)
    {
        $this->done[$id] = TRUE;
    }

//--------------------------------------------------------------------------------------------------

    function done_clear()
    {
        $this->done = [];
    }

//--------------------------------------------------------------------------------------------------
//   FILE
//--------------------------------------------------------------------------------------------------

    private function open($readonly = FALSE)
    {
        //open file
        if ($this->hfile === NULL)
        {
            $hfile = fopen($this->path, "c+b");
            if ($hfile === FALSE) return FALSE;

            $this->hfile = $hfile;
        };

        //lock file unless held strongly enough
        $mode = $readonly ? LOCK_SH : LOCK_EX;
        if ($this->lock < $mode) flock($this->hfile, $this->lock = $mode);

        return $this->hfile;
    }

//--------------------------------------------------------------------------------------------------

    function close()
    {
        if ($this->hfile === NULL) return;

        fclose($this->hfile);
        $this->hfile = NULL;
        $this->lock  = 0;
    }

//--------------------------------------------------------------------------------------------------

    private function append($list)
    {
        $hfile = $this->open();
        if ($hfile === FALSE) return FALSE;

        fseek($hfile, 0, SEEK_END);
        foreach ($list AS $value)
            if (fwrite($hfile, json_encode($value, CMS_AGENT_JSON_FLAG) . "\n") === FALSE) return FALSE;

        return TRUE;
    }

//--------------------------------------------------------------------------------------------------

    function clear()
    {
        $hfile = $this->open();
        if ($hfile !== FALSE) ftruncate($hfile, 0);
    }

//--------------------------------------------------------------------------------------------------

    function delete()
    {
        if (! is_file($this->path)) return;

        //close turn for callers waiting on lock
        $this->clear();
        $this->close();
        unlink($this->path);
    }
};