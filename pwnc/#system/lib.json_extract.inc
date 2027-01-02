<?php /*

   PWNC Web Platform
   Copyright © 2026–present Patrick Heyer
   https://pwnc.it

   This software is subject to the included license.
   Please see /LICENSE.md for full details.

*/

namespace cms;

//==================================================================================================
//   JSON EXTRACT CLASS
//==================================================================================================

//related functions
//--------------------------------------------------------------------------------------------------

function json_extract($source,
                      $target,
                      &$json   = NULL,
                      $minimum = 65536)
{
    $json = new _json_extract($source, $target, $minimum);
    return $json->text;
};

class _json_extract
{
    const MARKER = "\u{E001}base64:";
    const MASK   = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/=";

//properties
//--------------------------------------------------------------------------------------------------

    public $text        = FALSE; //json with markers
    public $list        = [];    //files extracted from source
    public $error       = FALSE; //file not writable

    private static $map = NULL;  //escape sequences of base64 characters

    //source
    private $source     = "";    //path of json file
    private $target     = "";    //directory of extracted files
    private $hfile      = NULL;  //open source file

    //blob
    private $hint       = "";    //declared blob type
    private $head       = "";    //first decoded bytes
    private $carry      = "";    //incomplete escape sequence
    private $pending    = "";    //base64 characters not yet decoded
    private $ended      = FALSE; //padding reached
    private $type       = "";    //blob type
    private $path       = "";    //blob path
    private $hblob      = NULL;  //open blob file

    //output
    private $keep       = 0;     //source position of first byte not yet in output

//methods
//--------------------------------------------------------------------------------------------------

    function __construct($source,
                         $target,
                         $minimum = 65536)
    {
        //store arguments
        $this->source = $source;
        $this->target = $target;

        //escape sequences of base64 characters
        if (self::$map === NULL)
        {
            self::$map = ["\\/" => "/", "\\n" => "", "\\r" => ""];

            foreach (str_split(self::MASK . "\r\n") AS $char)
            {
                $hex = bin2hex($char);
                self::$map["\\u00$hex"] = self::$map["\\u00" . strtoupper($hex)] = trim($char);
            };
        };

        //open source
        if (($this->hfile = $hfile = fopen($source, "rb")) === FALSE) return;

        $this->text = "";

        $small   = min($minimum, 256); //shortest blob candidate
        $buffer  = "";                 //unprocessed input
        $offset  = 0;                  //source position of buffer start
        $pos     = 0;                  //position in buffer
        $eof     = FALSE;              //input consumed
        $inside  = FALSE;              //inside string
        $text    = "";                 //raw string start
        $checked = FALSE;              //string checked for blob
        $blob    = FALSE;              //inside blob
        $begin   = 0;                  //source position of opening quote

        while (TRUE)
        {
            //refill buffer
            if (! $eof && (strlen($buffer) - $pos < 8))
            {
                $data = fread($hfile, 65536);
                if (($data === FALSE) || ($data === "")) $eof = TRUE;
                else
                {
                    $offset += $pos;
                    $buffer  = substr($buffer, $pos) . $data;
                    $pos     = 0;
                };
            };

            $length = strlen($buffer);
            if ($pos >= $length) break;

            //outside string
            if (! $inside)
            {
                //skip short strings without escape
                do
                {
                    $next = strpos($buffer, "\"", $pos);
                    if ($next === FALSE)
                    {
                        $pos = $length;
                        continue 2;
                    };

                    $body = $next + 1;
                    $stop = $body + (($body < $length) ? strcspn($buffer, "\"\\", $body) : 0);
                    $skip = ($stop < $length) && ($buffer[$stop] === "\"") &&
                            ($stop - $body < $small);

                    if ($skip) $pos = $stop + 1;
                }
                while ($skip);

                $inside  = TRUE;
                $text    = "";
                $checked = FALSE;
                $begin   = $offset + $next;
                $pos     = $body;
                continue;
            };

            //inside blob
            if ($blob)
            {
                $next = strpos($buffer, "\"", $pos);
                $stop = ($next === FALSE) ? $length : $next;
                $flag = $this->feed(substr($buffer, $pos, $stop - $pos)) &&
                        (($next === FALSE) || $this->close($begin, $offset + $stop));
                if ($this->error) break;

                //no base64 data
                if (! $flag)
                {
                    //rescan as plain string
                    $this->discard();
                    fseek($hfile, $begin + 1);
                    $buffer = "";
                    $offset = $begin + 1;
                    $pos    = 0;
                    $eof    = FALSE;
                    $blob   = FALSE;
                    continue;
                };

                //closing quote
                $pos = $stop;
                if ($next !== FALSE)
                {
                    $pos++;
                    $inside = FALSE;
                    $blob   = FALSE;
                };

                continue;
            };

            //inside plain string
            $stop = $pos + strcspn($buffer, "\"\\", $pos);
            if (($stop < $length) && ($buffer[$stop] === "\\"))
            {
                //escape sequence incomplete
                if (! $eof && ($length - $stop < 2))
                {
                    if (! $checked) $text .= substr($buffer, $pos, $stop - $pos);
                    $pos = $stop;
                    continue;
                };

                $stop = min($stop + 2, $length);
            };

            if (! $checked) $text .= substr($buffer, $pos, $stop - $pos);
            $pos = $stop;

            //check for blob
            $url = (strncasecmp($text, "data:", 5) === 0);
            if (
                 ! $checked
                 &&
                 (strlen($text) >= ($url ? $small : $minimum))

                 //data url prefix complete
                 &&
                 (! $url || (strlen($text) >= 1024) || (stripos($text, ";base64,") !== FALSE))
               )
            {
                $checked = TRUE;
                $blob    = $this->open($text);
                $text    = "";

                if ($this->error) break;
                if ($blob)        continue;
            };

            //closing quote
            if (($pos < $length) && ($buffer[$pos] === "\""))
            {
                $pos++;
                $inside = FALSE;
            };
        };

        //unterminated string or file not writable
        if ($inside) { $this->fail(); return; };

        //output rest of source
        fseek($hfile, $this->keep);
        $this->text .= stream_get_contents($hfile);
        fclose($hfile);
    }

//--------------------------------------------------------------------------------------------------

    function marker_index($value)
    {
        if (! is_string($value) || ! str_starts_with($value, self::MARKER)) return NULL;

        //marker of extracted file
        $index = (int)substr($value, strlen(self::MARKER));
        return (($value === self::MARKER . $index) && isset($this->list[$index])) ? $index : NULL;
    }

//--------------------------------------------------------------------------------------------------

    function marker_remove($node,
                           &$hit = NULL)
    {
        $result = [];
        $list   = array_is_list($node);

        foreach ($node AS $key => $value)
        {
            $_hit = FALSE;

            //file marker
            if ($this->marker_index($value) !== NULL)
            {
                if (! $list) $hit = TRUE;
                continue;
            };

            //nested value
            if (is_array($value))
            {
                $count = count($value);
                $value = $this->marker_remove($value, $_hit);

                if ($_hit && $list) continue; //list item holds file

                $hit = $hit || $_hit;
                if (! $value && $count) continue; //nothing left
            };

            if ($list) $result[]     = $value;
            else       $result[$key] = $value;
        };

        return $result;
    }

//--------------------------------------------------------------------------------------------------

    private function open($text)
    {
        //reset blob state
        $this->hint    = "";
        $this->head    = "";
        $this->carry   = "";
        $this->pending = "";
        $this->ended   = FALSE;

        //strip data url prefix
        if (preg_match("/^data:([^;,]*)(?:;[^;,=]+=[^;,]*)*;base64,/i", $text, $match))
        {
            $this->hint = preg_match("/^[a-z0-9.+-]+\/[a-z0-9.+-]+$/i", $match[1]) ?
                          strtolower($match[1]) : "";
            $text       = substr($text, strlen($match[0]));
        };

        //decode start of string
        if ($this->feed($text)) return TRUE;

        //no base64 data
        $this->discard();
        return FALSE;
    }

//--------------------------------------------------------------------------------------------------

    private function feed($raw)
    {
        //prepend incomplete escape sequence
        $raw         = $this->carry . $raw;
        $this->carry = "";

        //hold back incomplete escape sequence
        $tail = substr($raw, -5);
        if (($pos = strrpos($tail, "\\")) !== FALSE)
        {
            $pos += strlen($raw) - strlen($tail);
            if (strlen($raw) - $pos < ((($raw[$pos + 1] ?? "") === "u") ? 6 : 2))
            {
                $this->carry = substr($raw, $pos);
                $raw         = substr($raw, 0, $pos);
            };
        };

        //resolve escape sequences
        if (str_contains($raw, "\\")) $raw = strtr($raw, self::$map);

        //no base64 character or data after padding
        if (strspn($raw, self::MASK) !== strlen($raw)) return FALSE;
        if ($this->ended && ($raw !== "")) return FALSE;

        //decode complete groups
        $all           = $this->pending . $raw;
        $count         = strlen($all) - strlen($all) % 4;
        $part          = substr($all, 0, $count);
        $this->pending = substr($all, $count);
        $data          = base64_decode($part, TRUE);
        if ($data === FALSE) return FALSE;

        //padding reached
        if (str_contains(substr($part, -4), "=")) $this->ended = TRUE;

        //write decoded bytes
        return $this->write($data);
    }

//--------------------------------------------------------------------------------------------------

    private function write($data)
    {
        //blob file open
        if ($this->hblob !== NULL)
        {
            $this->error = fwrite($this->hblob, $data) !== strlen($data);
            return ! $this->error;
        };

        //collect first bytes
        $this->head .= $data;
        return (strlen($this->head) < 16) || $this->create();
    }

//--------------------------------------------------------------------------------------------------

    private function create()
    {
        //detect type
        $this->type = ($this->hint !== "") ? $this->hint : "application/octet-stream";
        foreach (["\x89PNG\r\n\x1a\n" => "image/png",
                  "\xFF\xD8\xFF"      => "image/jpeg",
                  "GIF87a"            => "image/gif",
                  "GIF89a"            => "image/gif",
                  "%PDF-"             => "application/pdf"] AS $signature => $mime)
        {
            if (str_starts_with($this->head, $signature)) $this->type = $mime;
        };

        if (str_starts_with($this->head, "RIFF") && (substr($this->head, 8, 4) === "WEBP"))
            $this->type = "image/webp";

        //open file
        $extension  = array_search($this->type, get_mime_type());
        $this->path = unique_filename($this->target . "attachment" . ($extension ? ".$extension" : ""));
        if (
             ! mkpath($this->target)
             ||
             (($this->hblob = fopen($this->path, "wb")) === FALSE)
           )
        {
            //file not writable
            $this->hblob = NULL;
            $this->error = TRUE;
            return FALSE;
        };

        //write first bytes
        $this->error = fwrite($this->hblob, $this->head) !== strlen($this->head);
        $this->head  = "";
        return ! $this->error;
    }

//--------------------------------------------------------------------------------------------------

    private function close($begin,
                           $at)
    {
        //incomplete data
        if ($this->carry !== "") return FALSE;

        //decode remaining characters
        if ($this->pending !== "")
        {
            $data = base64_decode($this->pending, TRUE);
            if (($data === FALSE) || $this->ended || ! $this->write($data)) return FALSE;

            $this->pending = "";
        };

        //short blob
        if (($this->hblob === NULL) && ! $this->create()) return FALSE;

        //finish blob file
        fclose($this->hblob);
        $this->hblob = NULL;

        //output up to marker
        $this->list[] = ["path" => $this->path, "type" => $this->type];
        $here         = ftell($this->hfile);
        fseek($this->hfile, $this->keep);
        $this->text  .= stream_get_contents($this->hfile, $begin + 1 - $this->keep) .
                        self::MARKER . (count($this->list) - 1);

        fseek($this->hfile, $here);
        $this->keep = $at;
        return TRUE;
    }

//--------------------------------------------------------------------------------------------------

    private function discard()
    {
        //remove blob file
        if ($this->hblob === NULL) return;

        fclose($this->hblob);
        unlink($this->path);
        $this->hblob = NULL;
    }

//--------------------------------------------------------------------------------------------------

    private function fail()
    {
        //close files
        fclose($this->hfile);
        $this->discard();

        //remove extracted files
        foreach ($this->list AS $entry) unlink($entry["path"]);
        $this->list = [];

        //source as is
        $this->text = read_file($this->source);
    }
};