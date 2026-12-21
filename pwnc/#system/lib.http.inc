<?php /*

   PWNC Web Platform
   Copyright © 2026–present Patrick Heyer
   https://pwnc.it

   This software is subject to the included license.
   Please see /LICENSE.md for full details.

*/

namespace cms;

//==================================================================================================
//   HTTP FUNCTIONS
//==================================================================================================

//constants
define("CMS_HTTP_TIMEOUT_TOTAL",      10);
define("CMS_HTTP_TIMEOUT_CHUNK",       5);
define("CMS_HTTP_SIZE_CHUNK",     524289);
define("CMS_HTTP_LIMIT",         1048576);

//related functions
//--------------------------------------------------------------------------------------------------

function http_fopen($url,
                    $post_data = NULL,
                    &$header   = NULL,
                    $option    = NULL)
{
    //failure reason
    $fail = function($message) use (&$header)
    {
        $header = ["#error" => $message];
        return FALSE;
    };

    //break address into components
    $url = analyze_url($url);
    if ($url === FALSE)        return $fail("invalid URL");    //invalid
    if ($url["host"] === NULL) return $fail("no host in URL"); //no host

    //scheme
    switch ($url["scheme"])
    {
    case "":
    case "http":

        $transport    = "tcp://";
        $port_default = 80;
        $context      = NULL;
        break;

    case "https":

        $transport    = "ssl://";
        $port_default = 443;
        $verify       = (bool)($option["verify"] ?? FALSE);
        $context      = stream_context_create(
            ["ssl" => ["verify_peer"      => $verify,
                       "verify_peer_name" => $verify]]);
        break;

    default:

        //impermissible scheme
        return $fail("unsupported scheme `" . $url["scheme"] . "`: expects http or https");
    };

    //address components
    $host  = $url["host"];
    $path  = ($url["path"] === NULL)  ? "/"           : $url["path"];
    $port  = ($url["port"] === NULL)  ? $port_default : (int)$url["port"];
    $query = ($url["query"] === NULL) ? ""            : "?" . $url["query"];

    //default http headers
    $default = ["Host"            => $host,
                "User-Agent"      => CMS_USER_AGENT,
                "Accept-Encoding" => "identity",
                "Connection"      => "close"];

    //identify request to own host (rate limit)
    if (strcasecmp($host, CMS_DOMAIN) === 0)
        $default["X-Pwnc-Token"] = cms_token_tag();

    //authorization
    if ($url["user"] !== NULL)
    {
        $authorization = $url["user"];
        if (isset($url["pass"])) $authorization .= ":" . $url["pass"];
        $default["Authorization"] = "Basic " . base64_encode($authorization);
    };

    //prepare request
    $head = "";
    $body = [];

    //form data
    if (is_array($post_data))
    {
        list($head, $body) = http_build_post($post_data);
    }

    //raw body
    elseif (isset($option["body"]))
    {
        $body = array_map("strval", (array)$option["body"]);
        $default["Content-Length"] = array_sum(array_map("strlen", $body));
    };

    //method
    $command = $body ? "POST" : "GET";

    //prepare header
    $array = (array)($option["header"] ?? []);
    $array = array_merge($array, array_diff_ukey($default, $array, "strcasecmp"));
    foreach ($array AS $key => $value) $head .= "$key: $value\r\n";

    //transfer budget
    $timeout_total = (int)($option["timeout_total"] ?? CMS_HTTP_TIMEOUT_TOTAL);
    $timeout_chunk = (int)($option["timeout_chunk"] ?? CMS_HTTP_TIMEOUT_CHUNK);

    //connect
    $hfile = @stream_socket_client(
        $transport . $host . ":$port",
        $error_number,
        $error,
        $timeout_total,
        STREAM_CLIENT_CONNECT,
        $context);
    if ($hfile === FALSE) return $fail("no connection to $host:$port ($error)"); //connection error

    //set handle budget
    http_state($hfile, "timeout_total", $timeout_total);
    http_state($hfile, "timeout_chunk", $timeout_chunk);
    http_state($hfile, "limit", (int)($option["limit"] ?? CMS_HTTP_LIMIT));

    //send request header
    $status = http_send(
        $hfile,
        "$command $path$query HTTP/1.1\r\n" .
        $head .
        "\r\n");

    //send request body
    if ($status !== FALSE)
    {
        foreach ($body AS $value)
        {
            $status = http_send($hfile, $value);
            if ($status === FALSE) break;
        };
    };

    if ($status === FALSE) { fclose($hfile); return $fail("sending request failed"); }; //error

    //receive http status code
    for ($i = 0; $i < 10; $i++)
    {
        $_header = http_fetch_header($hfile);
        if ($_header === FALSE) //error
        {
            fclose($hfile);
            return $fail("no response header received");
        };

        //check http status code
        if (! preg_match("/^(HTTP\/1\.\d)\s+([1-5]\d{2})(?:\s+(.+))?/", $_header, $match))
        {
            //invalid http status
            fclose($hfile);
            return $fail("invalid HTTP status line");
        };

        //continue on 1xx status
        if ($match[2] >= 200) break;
    };

    //store status
    $header = ["#version" => $match[1],
               "#status"  => $match[2]];
    if (isset($match[3])) $header["#message"] = $match[3];

    //retrieve header fields
    while (($_header = http_fetch_header($hfile)) !== FALSE)
    {
        //check for end of header (empty line)
        if ($_header === "") break; //end of header

        //keep header field
        if ($offset = strpos($_header, ":"))
        {
            $key   = strtolower(substr($_header, 0, $offset));
            $value = ltrim(substr($_header, $offset + 1));
            if (streq($key, "set-cookie")) $header[$key][]  = $value;
            elseif (isset($header[$key]))  $header[$key]   .= ", " . $value;
            else                           $header[$key]    = $value;
        };
    };

    //set chunked state
    http_state(
        $hfile, "chunk_remaining",
        preg_match("/\bchunked\b/i", $header["transfer-encoding"] ?? "") ? 0 : FALSE);

    //return connection
    return $hfile;
};

//--------------------------------------------------------------------------------------------------

function http_send($hfile,
                   $data) //string or stream
{
    //send stream in chunks
    if (is_resource($data))
    {
        rewind($data);

        while (! feof($data))
        {
            $buffer = fread($data, CMS_HTTP_SIZE_CHUNK);
            if (($buffer === FALSE) || ! http_send($hfile, $buffer)) return FALSE; //error
        };

        return TRUE;
    };

    $length = strlen($data); //data size
    $offset = 0;             //data offset
    $time   = time();        //chunk time

    stream_set_blocking($hfile, FALSE);

    while ($offset < $length)
    {
        //send data
        $_length = fwrite($hfile, substr($data, $offset, CMS_HTTP_SIZE_CHUNK));
        if ($_length === FALSE) return FALSE; //error

        if ($_length === 0)
        {
            //check chunk time
            if ((time() - $time) > CMS_HTTP_TIMEOUT_CHUNK) return FALSE; //timeout

            //wait
            usleep(10000);
            continue;
        };

        //advance offset
        $offset += $_length;
        $time    = time();
    };

    stream_set_blocking($hfile, TRUE);

    return TRUE;
};

//--------------------------------------------------------------------------------------------------

function http_fetch_header($hfile)
{
    $time    = time(); //chunk time
    $timeout = http_state($hfile, "timeout_chunk");

    stream_set_blocking($hfile, FALSE);

    while (! feof($hfile))
    {
        //retrieve single line
        $buffer = stream_get_line($hfile, CMS_HTTP_SIZE_CHUNK, "\n");

        if ($buffer === FALSE)
        {
            //check chunk time
            if ((time() - $time) > $timeout) return FALSE; //timeout

            //wait
            usleep(10000);
            continue;
        };

        if (($buffer === "") || ($buffer === "\r")) return ""; //end of header

        $buffer = trim($buffer);
        if ($buffer === "") continue; //ignore
        return $buffer; //data
    };

    stream_set_blocking($hfile, TRUE);

    return FALSE;
};

//--------------------------------------------------------------------------------------------------

function http_fetch_data($hfile,
                         &$error       = NULL,
                         $hfile_target = NULL)
{
    stream_set_blocking($hfile, FALSE);
    $buffer = http_get_contents($hfile, http_state($hfile, "limit"), $error, $hfile_target);

    fclose($hfile);
    http_state($hfile); //delete

    return $buffer;
};

//--------------------------------------------------------------------------------------------------

function http_state($hfile,
                    $key   = NULL,
                    $value = NULL)
{
    static $array = [];

    $id = (int)$hfile;

    //check if identical
    if (isset($array[$id]) && ($array[$id]["#id"] !== $hfile)) unset($array[$id]);

    //resource has been closed
    if (! is_resource($hfile)) { unset($array[$id]); return NULL; };

    //discard
    if ($key === NULL) { unset($array[$id]); return TRUE; };

    //read
    if ($value === NULL) return $array[$id][$key] ?? NULL;

    //write
    $array[$id] ??= ["#id" => $hfile];
    $array[$id][$key] = $value;

    return TRUE;
};

//--------------------------------------------------------------------------------------------------

function http_get_contents($hfile,
                           $length       = NULL,
                           &$error       = NULL,
                           $hfile_target = NULL)
{
    //set error and fail
    $fail = function($message) use (&$error)
    {
        $error = $message;
        return FALSE;
    };

    //retrieve remaining value
    $remaining = http_state($hfile, "chunk_remaining");
    if ($remaining === NULL) return $fail("invalid or closed handle");

    $chunked = $remaining !== FALSE;
    if (! $chunked) $remaining = CMS_HTTP_SIZE_CHUNK;

    $buffer  = "";     //data buffer
    $_length = 0;      //data buffer length
    $time    = time(); //total time
    $_time   = $time;  //chunk time

    //transfer budget
    $timeout_total = http_state($hfile, "timeout_total");
    $timeout_chunk = http_state($hfile, "timeout_chunk");

    while (($length === NULL) || ($_length < $length))
    {
        //start of chunk
        if ($chunked && ($remaining === 0))
        {
            //get chunk size, skip end bytes of previous chunk, loop until complete
            while ((($size = stream_get_line($hfile, 1024, "\n")) === FALSE) || (trim($size) === ""))
            {
                if ($size !== FALSE) continue; //end bytes read -> no wait

                $__time = time(); //current time

                //check timeout
                if (($__time - $time) > $timeout_total)
                    return $fail("timeout: total time of $timeout_total s exceeded");

                if (($__time - $_time) > $timeout_chunk)
                    return $fail("timeout: no data for $timeout_chunk s");

                usleep(10000);
            };

            //check chunk size
            $size = trim($size);
            if (! ctype_xdigit($size)) return $fail("invalid chunk size");

            $remaining = hexdec($size);
            if ($remaining === 0) //end of stream
                return ($hfile_target === NULL) ? $buffer : $_length;

            $_time = time(); //reset chunk time
        };

        $__length = ($length === NULL) ? $remaining : min($length - $_length, $remaining);

        //retrieve data chunk
        $_buffer = stream_get_contents($hfile, $__length);
        if ($_buffer === FALSE) return $fail("read error");

        if ($_buffer === "") //no data
        {
            if (feof($hfile)) break; //end of stream

            $__time = time(); //current time

            //check timeout
            if (($__time - $time) > $timeout_total)
                return $fail("timeout: total time of $timeout_total s exceeded");

            if (($__time - $_time) > $timeout_chunk)
                return $fail("timeout: no data for $timeout_chunk s");

            //wait
            usleep(10000);
            continue;
        };

        //append to buffer or write to target
        $__length = strlen($_buffer);
        if ($hfile_target === NULL)                            $buffer .= $_buffer;
        elseif (fwrite($hfile_target, $_buffer) !== $__length) return $fail("write error");

        $_length   += $__length;
        $remaining -= $__length;

        //chunk has been completed
        if (! $chunked && ($remaining === 0)) $remaining = CMS_HTTP_SIZE_CHUNK; //reset chunk size

        //reset chunk time
        $_time = time();
    };

    //store remaining value
    if ($chunked) http_state($hfile, "chunk_remaining", $remaining);

    return ($hfile_target === NULL) ? $buffer : $_length;
};

//--------------------------------------------------------------------------------------------------

function http_header($url)
{
    $hfile = http_fopen($url, NULL, $header);
    if ($hfile === FALSE) return FALSE;
    fclose($hfile);
    return $header;
};

//--------------------------------------------------------------------------------------------------

function http_request($url,
                      $option  = NULL,
                      &$header = NULL)
{
    $option["verify"] ??= TRUE; //verify ssl certificate

    //connect and send if option has body
    $hfile = http_fopen($url, NULL, $header, $option);
    if ($hfile === FALSE) return FALSE;

    //fetch and return reply
    return http_fetch_data($hfile);
};

//--------------------------------------------------------------------------------------------------

function http_post($url,
                   $data,
                   &$header = NULL)
{
    if (! is_array($data)) return FALSE; //no post data

    //connect and send data
    $hfile = http_fopen($url, $data, $header);
    if ($hfile === FALSE) return FALSE;

    //fetch and return reply
    return http_fetch_data($hfile);
};

//--------------------------------------------------------------------------------------------------

function http_build_post($data)
{
    //overload method so it treats file arrays as leaves
    $iterator = new \RecursiveIteratorIterator(
        new class($data) extends \RecursiveArrayIterator
        {
            public function hasChildren(): bool
            {
                $value = $this->current();
                return is_array($value) && ! isset($value["data"]);
            }
        },
        \RecursiveIteratorIterator::LEAVES_ONLY);

    //process data
    $entry = [];
    foreach ($iterator AS $value)
    {
        //reconstruct php array notation
        $depth = $iterator->getDepth();
        $name  = (string)$iterator->getSubIterator(0)->key();
        for ($i = 1; $i <= $depth; $i++)
            $name .= "[" . (string)$iterator->getSubIterator($i)->key() . "]";

        //file
        if (is_array($value) && isset($value["data"]))
        {
            $filename = (string)($value["filename"] ?? $value["name"] ?? $name);
            $content  = is_resource($value["data"]) ? $value["data"] : base64_decode($value["data"]);
            $entry[]  = [$name, $content, $filename,
                         $value["type"] ?? get_mime_type($filename)];
            continue;
        };

        //scalar
        $entry[] = [$name, $value];
    };

    //multipart body
    [$type, $body] = http_build_multipart($entry);

    //header
    $size = fn($value) => is_resource($value) ? fstat($value)["size"] : strlen($value);
    $head = "Content-Type: $type\r\n" .
            "Content-Length: " . array_sum(array_map($size, $body)) . "\r\n";

    return [$head, $body];
};

//--------------------------------------------------------------------------------------------------

function http_build_multipart($entry) //field and file entries
{
    $body     = [];
    $boundary = unique_id() . "-" . unique_id() . "-" . unique_id() . "-" . unique_id();

    foreach ($entry AS $value)
    {
        //file
        if (isset($value[2]))
        {
            $body[] = "--$boundary\r\n" .
                      "Content-Disposition: form-data; " .
                      "name=" . quote_http_param($value[0]) . "; " .
                      "filename=" . quote_http_param($value[2]) . "\r\n" .
                      "Content-Type: " . strip_controlchars($value[3]) . "\r\n" .
                      "\r\n";

            //important: memory optimization, keep in separate line
            $body[] = $value[1];

            $body[] = "\r\n";
            continue;
        };

        //field with network line breaks
        $body[] = "--$boundary\r\n" .
                  "Content-Disposition: form-data; " .
                  "name=" . quote_http_param($value[0]) . "\r\n" .
                  "\r\n" .
                  newline($value[1], "\r\n") . "\r\n";
    };

    $body[] = "--$boundary--\r\n"; //end of body

    return ["multipart/form-data; boundary=$boundary", $body];
};