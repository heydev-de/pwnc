<?php /*

   PWNC Web Platform
   Copyright © 2026–present Patrick Heyer
   https://pwnc.it

   This software is subject to the included license.
   Please see /LICENSE.md for full details.

*/

namespace cms;

//==================================================================================================
//   MCP FORM CLASS
//==================================================================================================

class mcp_form
{

//properties
//--------------------------------------------------------------------------------------------------

    private $address;          //page address
    private $base     = NULL;  //document base
    private $expire;           //lifetime of stored forms

    private $current  = NULL;  //open form
    private $fieldset = [];    //open fieldsets
    private $legend   = NULL;  //fieldset of open legend
    private $group    = FALSE; //disabled option group
    private $template = 0;     //open templates
    private $select   = NULL;  //open select

    private $list     = [];    //post forms
    private $slot     = [];    //id positions in view
    private $id       = [];    //element ids
    private $name     = [];    //field names
    private $control  = [];    //form controls
    private $button   = [];    //submit buttons

//--------------------------------------------------------------------------------------------------
//   COLLECT
//--------------------------------------------------------------------------------------------------

    function __construct($address,
                         $expire = NULL) //lifetime of stored forms or NULL
    {
        $this->address = $address;
        $this->expire  = $expire;
    }

//--------------------------------------------------------------------------------------------------

    function open($name,
                  $attr,
                  $html,
                  $offset) //content start
    {
        $string = fn($key) => is_string($attr[$key] ?? NULL) ?
                              htmlentities_decode($attr[$key]) : "";

        //id unless used before
        $id = $this->template ? "" : $string("id");
        if (isset($this->id[$id])) $id = "";
        $this->id[$id] = TRUE;

        switch ($name)
        {
        case "base":

            if (($this->base === NULL) && ! $this->template && isset($attr["href"]))
                $this->base = $this->absolute($this->address, $string("href")) ?: $this->address;
            break;

        case "form":

            if (($this->current !== NULL) || $this->template) break; //nested or template form

            //open form without post target
            $this->current = FALSE;
            if (strcasecmp($string("method"), "post")) break; //other method

            //target address
            $action = $this->target($string("action"));
            if ($action === NULL) break; //no valid target

            //register post form
            $this->current              = count($this->list);
            $this->list[$this->current] =
                [$action, $id, $this->enctype($string("enctype"))];

            return $this->current;

        case "template":

            $this->template++;
            break;

        case "fieldset":

            $this->fieldset[] = [isset($attr["disabled"]), FALSE];
            break;

        case "legend":

            //first legend of fieldset
            $top = array_key_last($this->fieldset);
            if (($top === NULL) || $this->fieldset[$top][1]) break;

            //controls in legend are not disabled
            $this->fieldset[$top][1] = TRUE;
            if ($this->fieldset[$top][0])
            {
                $this->fieldset[$top][0] = FALSE;
                $this->legend            = $top;
            };
            break;

        case "optgroup":

            $this->group = isset($attr["disabled"]);
            break;

        case "option":

            if ($this->select === NULL) break; //no open select

            //option value or text
            $value = isset($attr["value"]) ? $string("value") : trim(preg_replace("/\s+/", " ",
                     htmlentities_decode(substr($html, $offset, strcspn($html, "<", $offset)))));

            $this->select[3][] = [$value, isset($attr["selected"]),
                                  isset($attr["disabled"]) || $this->group];
            break;

        case "button":
        case "input":
        case "select":
        case "textarea":

            //close previous select and option group
            if ($name === "select")
            {
                $this->close_select();
                $this->group = FALSE;
            };

            //owner form and field name
            $owner = isset($attr["form"]) ? "#" . $string("form") : $this->current;
            $field = $string("name");

            if (
                 $this->template || in_array($owner, [NULL, FALSE], TRUE) ||
                 isset($attr["disabled"]) || in_array(TRUE, array_column($this->fieldset, 0), TRUE)
               )
                break; //not submitted

            //field name as written
            if ($field !== "") $this->name[] = [$owner, $field];

            //submit button
            $type  = strtolower($string("type"));
            $image = ($name === "input") && ($type === "image");

            if (
                 (($name === "button") && ($type !== "button") && ($type !== "reset")) ||
                 (($name === "input") && ($type === "submit")) || $image
               )
            {
                //other method
                if (in_array(strtolower($string("formmethod")), ["get", "dialog"], TRUE)) break;

                //image button clicked at origin
                if ($image)
                {
                    $prefix = ($field === "") ? "" : "$field.";
                    $entry  = ["{$prefix}x" => "0", "{$prefix}y" => "0"];
                }
                else
                {
                    //clicked button value
                    $value = (($name === "input") && ! isset($attr["value"])) ?
                             "Submit" : $string("value");
                    $entry = ($field === "") ? [] : [$field => $value];
                };

                //own target address and encoding
                $action  = isset($attr["formaction"]) ?
                           $this->target($string("formaction")) : FALSE;
                $enctype = isset($attr["formenctype"]) ?
                           $this->enctype($string("formenctype")) : FALSE;

                $this->button[] = [$owner, $entry, $image, $action, $enctype];
                break;
            };

            if (($name === "button") || ($field === "")) break; //not submitted

            //open select
            if ($name === "select")
            {
                $this->select = [$owner, $field, isset($attr["multiple"]), [],
                                 (int)$string("size") > 1]; //list box
                break;
            };

            //textarea content
            if ($name === "textarea")
            {
                $end   = stripos($html, "</textarea", $offset) ?: strlen($html);
                $value = substr($html, $offset, $end - $offset);
                if (($value[0] ?? "") === "\n") $value = substr($value, 1); //leading newline

                $this->control[] = [$owner, $field, [htmlentities_decode($value)], FALSE, FALSE];
                break;
            };

            if (in_array($type, ["button", "reset", "file"], TRUE)) break; //never filled in

            //input value
            $choice = ($type === "checkbox") || ($type === "radio");
            $value  = ($choice && ! isset($attr["value"])) ? "on" : $string("value");
            if (! $choice) $value = $this->sanitize($type, $value, $string);

            $this->control[] =
                [$owner,
                 $field,
                 (! $choice || isset($attr["checked"])) ? [$value] : [],
                 $choice ? $type : FALSE,
                 ($type === "radio") && ($value === "")];
        };

        return NULL; //no post form
    }

//--------------------------------------------------------------------------------------------------

    function mark($form,
                  $position) //id position in view
    {
        $this->slot[$form] = $position;
    }

//--------------------------------------------------------------------------------------------------

    function close($name)
    {
        switch ($name)
        {
        case "form":

            //close form outside template
            if (! $this->template) $this->current = NULL;
            break;

        case "fieldset":

            array_pop($this->fieldset);
            if ($this->legend === count($this->fieldset)) $this->legend = NULL;
            break;

        case "legend":

            if ($this->legend === NULL) break; //no legend of disabled fieldset

            //legend ends, fieldset disables again
            $this->fieldset[$this->legend][0] = TRUE;
            $this->legend                     = NULL;
            break;

        case "optgroup":

            $this->group = FALSE;
            break;

        case "select":

            $this->close_select();
            break;

        case "template":

            $this->template = max($this->template - 1, 0);
        };
    }

//--------------------------------------------------------------------------------------------------

    function finish($view)
    {
        $this->close_select();

        //form records and id aliases
        $form = $alias = [];

        foreach ($this->list AS $key => [$action, $_id, $enctype])
        {
            $form[$key] = ["action" => $action, "enctype" => $enctype, "name" => [],
                           "click" => [], "value" => [], "omit" => []];
            if ($_id !== "") $alias["#$_id"] = $key;
        };

        //field names as written
        foreach ($this->name AS [$owner, $field])
        {
            $owner = $alias[$owner] ?? $owner;
            if (! isset($form[$owner])) continue; //no post form

            $key = str_ends_with($field, "[]") ? substr($field, 0, -2) : $field;
            $form[$owner]["name"][$key] = $field;
        };

        //group submit buttons by form
        $button = [];
        foreach ($this->button AS [$owner, $entry, $image, $action, $enctype])
            $button[$alias[$owner] ?? $owner][] = [$entry, $image, $action, $enctype];

        foreach ($button AS $owner => $array)
        {
            if (! isset($form[$owner])) continue; //no post form

            //button targets and encodings
            foreach ($array AS [$entry, $image, $action, $enctype])
                if ($entry && (($action !== FALSE) || ($enctype !== FALSE)))
                    $form[$owner]["click"][] =
                        [array_key_first($entry), $image ? NULL : reset($entry), $action, $enctype];

            if (count($array) !== 1) continue; //caller chooses button

            //add single submit button of form
            [$entry, , $action, $enctype] = $array[0];
            foreach ($entry AS $field => $value)
                $this->control[] = [$owner, $field, [$value], TRUE, FALSE];

            if ($action !== FALSE)  $form[$owner]["action"]  = $action;
            if ($enctype !== FALSE) $form[$owner]["enctype"] = $enctype;
        };

        //assign controls
        $choice = $fallback = $radio = [];
        foreach ($this->control AS [$owner, $field, $value, $flag, $empty])
        {
            $owner = $alias[$owner] ?? $owner;
            if (! isset($form[$owner])) continue; //no post form

            if ($value)
            {
                //replace checked radio button of group
                $list = $form[$owner]["value"][$field] ?? [];
                if ($flag === "radio")
                {
                    $last = $radio[$owner][$field] ?? NULL;
                    if ($last !== NULL) array_splice($list, $last, 1);
                    $radio[$owner][$field] = count($list);
                };

                $form[$owner]["value"][$field] = array_merge($list, $value);
            };

            if ($flag)      $choice[$owner][$field] = ($choice[$owner][$field] ?? FALSE) || $empty;
            elseif ($value) $fallback[$owner][$field] = end($value);
        };

        //choices left out when emptied
        foreach ($choice AS $owner => $array)
            foreach ($array AS $field => $empty)
                if (! $empty) $form[$owner]["omit"][$field] = $fallback[$owner][$field] ?? NULL;

        //form ids from form data and caller
        $insert = [];
        foreach ($form AS $key => $data)
        {
            $id = hash_hmac("ripemd128", serialize($data), mcp_http_header("authorization") ?? "");
            if (isset($this->slot[$key])) $insert[$this->slot[$key]] = $id;

            //store form
            if ($this->expire !== NULL) cms_cache(self::key($id), $data, TRUE, $this->expire);
        };

        //insert form ids
        krsort($insert);
        foreach ($insert AS $position => $id) $view = substr_replace($view, $id, $position, 0);

        return $view;
    }

//--------------------------------------------------------------------------------------------------

    private function foreign()
    {
        return normalize_url($this->address, TRUE) !== normalize_url(CMS_ROOT_URL, TRUE);
    }

//--------------------------------------------------------------------------------------------------

    private function absolute($base,
                              $url)
    {
        //address without scheme on foreign page
        if (str_starts_with($url, "//") && $this->foreign())
            $url = parse_url($base, PHP_URL_SCHEME) . ":" . $url;

        return absolute_path($base, $url);
    }

//--------------------------------------------------------------------------------------------------

    private function target($url)
    {
        //absolute address without fragment
        $url = ($url === "") ? $this->address : $this->absolute($this->base ?? $this->address, $url);
        if ($url === FALSE) return NULL; //invalid url
        $url = explode("#", $url, 2)[0];

        //local target of foreign page
        if ((normalize_url($url, TRUE) === normalize_url(CMS_ROOT_URL, TRUE)) && $this->foreign()) return NULL;

        return $url;
    }

//--------------------------------------------------------------------------------------------------

    private function enctype($value)
    {
        $value = strtolower($value);

        return in_array($value, ["multipart/form-data", "text/plain"], TRUE) ?
               $value : "application/x-www-form-urlencoded";
    }

//--------------------------------------------------------------------------------------------------

    private function sanitize($type,
                              $value,
                              $string) //attribute reader
    {
        switch ($type)
        {
        case "hidden":

            //encoding of form
            return strcasecmp($string("name"), "_charset_") ? $value : "UTF-8";

        case "email":
        case "url":

            return trim(str_replace(["\r", "\n"], "", $value), " \t\f");

        case "color":

            return preg_match("/^#[0-9a-f]{6}$/iD", $value) ? strtolower($value) : "#000000";

        case "number":

            return (preg_match("/^-?(?:\d*\.\d+|\d+(?:\.(?=[eE]))?)(?:[eE][-+]?\d+)?$/D", $value) &&
                    is_finite((float)$value)) ? $value : "";

        case "range":

            //limits
            $min  = $string("min");
            $max  = $string("max");
            $base = is_numeric($min) ? +$min : (is_numeric($value) ? +$value : 0);
            $min  = is_numeric($min) ? +$min : 0;
            $max  = max($min, is_numeric($max) ? +$max : 100);

            //value within limits
            $value = is_numeric($value) ? max($min, min(+$value, $max)) : ($min + $max) / 2;

            //nearest step
            $step = $string("step");
            if (strcasecmp($step, "any"))
            {
                $step = ((float)$step > 0) ? (float)$step : 1;
                $snap = $base + floor(($value - $base) / $step + 0.5) * $step;
                if ($snap < $min) $snap += $step;
                if ($snap > $max) $snap -= $step;
                if ($snap >= $min) $value = $snap; //step within limits
            };

            return (string)round($value, 10);

        case "date":
        case "month":
        case "week":
        case "time":
        case "datetime-local":

            return $this->date($type, $value);
        };

        //text
        return str_replace(["\r", "\n"], "", $value);
    }

//--------------------------------------------------------------------------------------------------

    private function date($type,
                          $value)
    {
        //parts of value
        $clock   = "(\d\d):(\d\d)(?::(\d\d)(?:\.(\d{1,3}))?)?";
        $pattern = ["date"           => "(\d{4,})-(\d\d)-(\d\d)",
                    "month"          => "(\d{4,})-(\d\d)",
                    "week"           => "(\d{4,})-W(\d\d)",
                    "time"           => $clock,
                    "datetime-local" => "(\d{4,})-(\d\d)-(\d\d)[T ]$clock"];

        if (! preg_match("/^$pattern[$type]$/D", $value, $part)) return ""; //not of type

        //time of day
        $time = array_slice($part, ($type === "time") ? 1 : 4);
        if ($time && (($time[0] > 23) || ($time[1] > 59) || (($time[2] ?? 0) > 59)))
            return ""; //no time of day

        if ($type === "time") return $value;

        //year and number of month or week
        [, $year, $number] = $part;
        $day = $part[3] ?? 1;
        if (($year < 1) || ($year > 275760)) return ""; //no year

        $leap = ! ($year % 4) && (($year % 100) || ! ($year % 400));
        $week = fn($y) => ($y + intdiv($y, 4) - intdiv($y, 100) + intdiv($y, 400)) % 7;
        $last = ($type === "week") ? 52 + (($week($year) === 4) || ($week($year - 1) === 3)) : 12;
        $days = [31, $leap ? 29 : 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31][$number - 1] ?? 0;

        if (($number < 1) || ($number > $last)) return ""; //no month or week
        if (($day < 1) || (($type !== "week") && ($day > $days))) return ""; //no day

        //latest date
        $max = ($type === "week") ? [275760, 37, 1] : [275760, 9, 13];
        $now = [$year, $number, $day];
        if ($now > $max) return ""; //after latest date

        if ($type !== "datetime-local") return $value;

        //shortest local date and time
        [$hour, $minute, $second, $fraction] = $time + [2 => "00", 3 => ""];
        $fraction = rtrim($fraction, "0");
        if (($now == $max) && ((int)$hour || (int)$minute || (int)$second || ($fraction !== "")))
            return ""; //after latest time

        $second = ((int)$second || ($fraction !== "")) ?
                  ":$second" . (($fraction !== "") ? ".$fraction" : "") : "";

        return sprintf("%04d-%02d-%02dT%s:%s%s", $year, $number, $day, $hour, $minute, $second);
    }

//--------------------------------------------------------------------------------------------------

    private function close_select()
    {
        if ($this->select === NULL) return; //no open select

        [$owner, $field, $multiple, $option, $box] = $this->select;
        $this->select = NULL;

        //selected and enabled options
        $enabled  = fn($entry) => ! $entry[2];
        $selected = array_filter($option, fn($entry) => $entry[1]);

        //single select takes last selected or first enabled option of drop down
        if (! $multiple)
            $selected = $selected ? [end($selected)] :
                        ($box ? [] : array_slice(array_filter($option, $enabled), 0, 1));

        //submitted values
        $value = array_column(array_filter($selected, $enabled), 0);

        $this->control[] = [$owner, $field, $value, $multiple,
                            in_array("", array_column($option, 0), TRUE)];
    }

//--------------------------------------------------------------------------------------------------
//   SUBMIT
//--------------------------------------------------------------------------------------------------

    static function action($id,
                           $input = NULL) //form data of caller
    {
        if (! is_string($id)) return NULL; //no form

        //read cache file
        $code = hash("ripemd128", self::key($id));
        $path = dirname(__DIR__, 2) . "/data/#cache/" .
                substr($code, 0, 4) . "/" . substr($code, 4) . ".ser";

        $data = is_file($path) ? unserialize(file_get_contents($path)) : NULL;

        //target of clicked button
        $click = self::click($data, $input);
        if (($click[2] ?? FALSE) !== FALSE) return $click[2];

        return $data["action"] ?? NULL;
    }

//--------------------------------------------------------------------------------------------------

    static function branch($value)
    {
        //array that is neither file nor multilingual value
        return is_array($value)        &&
               ! isset($value["data"]) &&
               ! isset($value["url"])  &&
               ! array_key_exists("", $value);
    }

//--------------------------------------------------------------------------------------------------

    static function apply()
    {
        $argument = mcp::$json["params"]["arguments"] ?? [];
        $form     = $argument["form"] ?? NULL;
        $edit     = $argument["form_edit"] ?? NULL;
        if (($form === NULL) && ($edit === NULL)) return; //no form and no edit

        //retrieve stored form
        $data = ["action" => FALSE, "value" => [], "omit" => []];
        if ($form !== NULL)
        {
            $data = is_string($form) ?
                    cms_cache(self::key($form), NULL, FALSE, mcp::DIFF_EXPIRE) : NULL;

            if (! is_array($data))
                mcp::send_error("Unknown `form` (kept for one hour): retrieve the page again.");

            mcp::$post_form = $data;
        };

        $input = $argument["form_data"] ?? [];
        if (! is_array($input)) mcp::send_error("Invalid `form_data`: expects object.");
        if (! is_array($edit ?? [])) mcp::send_error("Invalid `form_edit`: expects object.");

        //target of clicked or single submit button
        $click = self::click($data, $input);
        if (($click ? $click[2] : $data["action"]) === NULL)
            mcp::send_error("Refused: `formaction` of the button is invalid " .
                            "or targets this server from a foreign page.");

        //encoding of clicked button
        if (($click[3] ?? FALSE) !== FALSE) mcp::$post_form["enctype"] = $click[3];

        //flatten field names of caller
        $field   = $data["value"] + $data["omit"];
        $post    = [];
        $flatten = function($array, $prefix) use (&$flatten, &$post, $field)
        {
            foreach ($array AS $key => $value)
            {
                $key = ($prefix === "") ? (string)$key : $prefix . "[$key]";

                //nested fields
                if (

                //array of fields
                     self::branch($value)
                     &&

                //keys as name parts
                     (! array_is_list($value) || isset($field["{$key}[0]"]))
                   )
                {
                    $flatten($value, $key);
                    continue;
                };

                //list field
                if (str_ends_with($key, "[]"))
                {
                    $key = substr($key, 0, -2);
                    mcp::$post_form["name"][$key] ??= "{$key}[]";
                    if (! in_array($value, [NULL, FALSE, ""], TRUE)) $value = (array)$value;
                };

                $post[$key] = $value;
            };
        };
        $flatten($input, "");

        //replace text in field values
        foreach ($edit ?? [] AS $name => $list)
        {
            //value of caller or single shown value
            $name  = (string)$name;
            $error = "Invalid `form_edit` of `$name`: ";
            $shown = str_ends_with($name, "[]") ? [] : ($data["value"][$name] ?? []);
            $value = array_key_exists($name, $post) ? $post[$name] :
                     ((count($shown) === 1) ? end($shown) : NULL);

            //multilingual value as string
            if (is_array($value) && array_key_exists("", $value))
                $value = language_set_array($value);

            if (! is_string($value) || ! is_array($list))
                mcp::send_error($error . "expects list of edits of a text field.");

            //edits of whole value or by language
            $whole = array_is_list($list);

            foreach ($whole ? [$list] : $list AS $language => $item_list)
            {
                if (! is_array($item_list) || ! array_is_list($item_list))
                    mcp::send_error($error . "expects list of edits per language.");

                $string = $whole ? $value : language_get($value, (string)$language, TRUE);

                //replace text as value or as shown in source
                $string = self::replace($string, $item_list, TRUE, $message);
                if ($string === NULL) mcp::send_error($error . $message);

                $value = $whole ? $string : language_set($value, $string, (string)$language);
            };

            $post[$name] = $value;
        };

        //complete with form values
        $default = [];
        $omit    = $data["omit"];
        foreach (array_keys($field) AS $name)
        {
            $name = (string)$name;
            $key  = str_ends_with($name, "[]") ? substr($name, 0, -2) : $name;

            //keep shown value
            if (! array_key_exists($key, $post))
            {
                if ($value = $data["value"][$name] ?? [])
                    $default[$key] = (($key === $name) && (count($value) === 1)) ?
                                     end($value) : $value;
                continue;
            };

            //value of caller
            if (! in_array($post[$key], [NULL, FALSE, "", [], [""]], TRUE)) continue;

            //empty field
            if (! array_key_exists($name, $omit)) $post[$key] = ($key === $name) ? "" : [""];
            elseif ($omit[$name] !== NULL)        $post[$key] = $omit[$name];
            else                                  unset($post[$key]);
        };

        mcp::$json["params"]["arguments"]["form_data"] = $default + $post;
    }

//--------------------------------------------------------------------------------------------------

    static function replace($string,
                            $list,
                            $decode = FALSE, //match text as shown in source
                            &$error = NULL)
    {
        $string = (string)$string;

        foreach ($list AS $i => $item)
        {
            //find and replace
            $find    = $item["find"]    ?? NULL;
            $replace = $item["replace"] ?? NULL;

            if (! is_string($find) || ($find === "") || ! is_string($replace))
            {
                $error = "each edit expects `find` and `replace`.";
                return NULL;
            };

            //text as shown in source
            if ($decode && ! str_contains($string, $find))
            {
                $find    = htmlentities_decode($find);
                $replace = htmlentities_decode($replace);
            };

            //no match
            if (! ($count = substr_count($string, $find)))
            {
                $error = "`find` of edit " . ($i + 1) . " not found.";
                return NULL;
            };

            //ambiguous match
            if (($count > 1) && empty($item["all"]))
            {
                $error = "`find` of edit " . ($i + 1) . " occurs $count times: " .
                         "add context or set `all`.";
                return NULL;
            };

            $string = str_replace($find, $replace, $string);
        };

        return $string;
    }

//--------------------------------------------------------------------------------------------------

    private static function click($data,
                                  $input) //form data of caller
    {
        if (! ($data["click"] ?? [])) return NULL; //no button with own target

        //button clicked by caller
        $input = self::flat($input);
        foreach ($data["click"] AS $click)
        {
            [$field, $value] = $click;

            if (
                 is_scalar($input[$field] ?? NULL)
                 &&
                 (($value === NULL) || ((string)$input[$field] === $value))
               )
                return $click;
        };

        return NULL;
    }

//--------------------------------------------------------------------------------------------------

    private static function flat($input,
                                 $prefix = "") //name of parent field
    {
        //values by field name
        $flat = [];
        foreach (is_array($input) ? $input : [] AS $key => $value)
        {
            $key = ($prefix === "") ? (string)$key : $prefix . "[$key]";

            if (self::branch($value)) $flat += self::flat($value, $key);
            else                      $flat[$key] = $value;
        };

        return $flat;
    }

//--------------------------------------------------------------------------------------------------

    private static function key($id)
    {
        //cache key of caller
        return "agent.form." . hash("sha256", mcp_http_header("authorization") ?? "") . ".$id";
    }
};