<?php /*

   PWNC Web Platform
   Copyright © 2026–present Patrick Heyer
   https://pwnc.it

   This software is subject to the included license.
   Please see /LICENSE.md for full details.

*/

namespace cms;

//==================================================================================================
//   MCP CLASS
//==================================================================================================

//related functions
//--------------------------------------------------------------------------------------------------

function mcp_http_header($name)
{
    static $array = NULL;

    if ($array === NULL)
    {
        if (function_exists("getallheaders"))
        {
            foreach (getallheaders() AS $key => $value)
                $array[strtolower($key)] = $value;
        }
        else
        {
            foreach ($_SERVER AS $key => $value)
            {
                switch ($key)
                {
                case "CONTENT_LENGTH":
                case "CONTENT_TYPE":

                    break;

                default:

                    if (substr($key, 0, 5) !== "HTTP_") continue 2;
                    $key = substr($key, 5);
                };

                $array[strtolower(str_replace("_", "-", $key))] = $value;
            };
        };
    };

    return $array[strtolower($name)] ?? NULL;
};

//--------------------------------------------------------------------------------------------------

function mcp_llm_view($html,
                      $mcp_form = NULL)
{
    $verbatim = 1;
    $void     = 2;
    $remove   = 4;

    $config = [
        "html"       => ["lang" => TRUE], "body" => [], "head" => [], "title" => [],
        "meta"       => ["" => $void, "content" => TRUE, "http-equiv" => TRUE, "name" => "description|keywords|robots|generator", "property" => TRUE],
        "link"       => ["" => $void, "href" => TRUE, "hreflang" => TRUE, "rel" => "canonical|sitemap|alternate"],
        "base"       => ["" => $void, "href" => TRUE],
        "h1"         => [], "h2" => [], "h3" => [], "h4" => [], "h5" => [], "h6" => [], "p" => [],
        "strong"     => [], "em" => [], "mark" => [], "del" => [], "ins" => [],
        "pre"        => ["" => $verbatim], "code" => ["" => $verbatim],
        "ul"         => [], "ol" => [], "li" => [],
        "dl"         => [], "dt" => [], "dd" => [],
        "blockquote" => [],
        "br"         => ["" => $void], "hr" => ["" => $void],
        "table"      => [], "tr" => [], "th" => ["colspan" => TRUE, "rowspan" => TRUE], "td" => ["colspan" => TRUE, "rowspan" => TRUE],
        "a"          => ["href" => TRUE, "title" => TRUE],
        "img"        => ["" => $void, "alt" => TRUE, "src" => "\S"],
        "form"       => ["action" => TRUE, "enctype" => TRUE, "method" => TRUE],
        "label"      => ["for" => TRUE],
        "button"     => ["disabled" => TRUE, "form" => TRUE, "formaction" => TRUE, "formenctype" => TRUE, "formmethod" => TRUE, "name" => TRUE, "type" => TRUE, "value" => TRUE],
        "input"      => ["" => $void, "checked" => TRUE, "disabled" => TRUE, "form" => TRUE, "formaction" => TRUE, "formenctype" => TRUE, "formmethod" => TRUE, "name" => TRUE, "placeholder" => TRUE, "type" => TRUE, "value" => TRUE],
        "select"     => ["disabled" => TRUE, "form" => TRUE, "multiple" => TRUE, "name" => TRUE],
        "option"     => ["disabled" => TRUE, "selected" => TRUE, "value" => TRUE],
        "textarea"   => ["" => $verbatim, "disabled" => TRUE, "form" => TRUE, "name" => TRUE],
        "iframe"     => ["src" => TRUE],
        "script"     => ["" => $verbatim, "src" => TRUE, "type" => TRUE],
        "noscript"   => ["" => $remove],
        "style"      => ["" => $remove],
        "svg"        => ["" => $remove]
    ];

    $html   = newline($html);
    $size   = strlen($html);
    $buffer = "";
    $stack  = [];
    $offset = 0;
    $ignore = NULL; //ignored content offset

    $append = function($text) use (&$buffer)
    {
        //collapse whitespace
        $text = preg_replace_callback(
            "/(\s*\n\s*)|(\s+)/",
            fn($m) => isset($m[2]) ? " " : "\n", $text);

        //process buffer ending
        switch ($buffer[-1] ?? "")
        {
        case "\n":

            $text = ltrim($text, "\n ");
            break;

        case " ":

            if (($text[0] ?? "") === "\n")
            {
                $buffer = substr($buffer, 0, -1);
                break;
            };

            $text = ltrim($text, " ");
            break;

        case ">":

            if (($buffer[strrpos($buffer, "<") + 1] ?? "") !== "/") $text = ltrim($text, " ");
        };

        $buffer .= $text;
    };

    $tag_open = function($name, $attr)
    {
        ksort($attr, SORT_NATURAL);

        $text = "<$name";
        foreach ($attr AS $key => $value)
            $text .= ($value === TRUE) ? " $key" :
                     " $key=\"" . str_replace("\"", "&quot;", $value) . "\"";

        return $text . ">";
    };

    $find_closing_tag = function($name, $offset) use ($html, $size)
    {
        $start = stripos($html, "</$name", $offset);
        $flag  = $start === FALSE;
        $end   = $flag ? FALSE : strpos($html, ">", $start);
        return [$flag ? $size : $start, ($end === FALSE) ? $size : $end + 1];
    };

    while ($offset < $size)
    {
        //seek tag
        $start = strpos($html, "<", $offset);

        //end reached
        if ($start === FALSE)
        {
            //output remaining text
            $append(substr($html, $offset));
            break;
        };

        //output text
        $append(substr($html, $offset, $start - $offset));

        //comment
        if (substr($html, $start, 4) === "<!--")
        {
            $end    = strpos($html, "-->", $start + 4);
            $offset = ($end === FALSE) ? $size : $end + 3;
            continue;
        };

        $close  = ($html[$start + 1] ?? "") === "/";
        $offset = $start + ($close ? 2 : 1);
        $length = strcspn($html, "\t\n\f\r />", $offset);
        $name   = strtolower(substr($html, $offset, $length));

        //verify tag
        if (! preg_match("/^[a-z!?]/", $name))
        {
            $buffer .= "<";
            $offset  = $start + 1;
            continue;
        };

        //closing tag
        if ($close)
        {
            //close form element
            $mcp_form?->close($name);

            $end    = strpos($html, ">", $start);
            $offset = ($end === FALSE) ? $size : $end + 1;
            $i      = count($stack) - 1;

            //seek opening tag entry
            for ($key = $i; ($key >= 0) && ($stack[$key][0] !== $name); $key--);
            if ($key < 0) continue;

            for (; $i >= $key; $i--)
            {
                //generate closing tag
                $buffer .= $stack[$i][1];

                //remove ignored content
                if ($stack[$i][2] ?? FALSE)
                {
                    $buffer = substr($buffer, 0, $ignore);
                    $ignore = NULL;
                };

                array_pop($stack);
            };
            continue;
        };

        //opening tag
        $start = $offset + $length;
        preg_match("/\\G(?>[^>\"']++|\"[^\"]*+\"?|'[^']*+'?)*+/", $html, $m, 0, $start);
        $end = $start + strlen($m[0]);

        $text = substr($html, $start, $end - $start);
        $attr = [];
        $trig = [];

        preg_match_all("/[\s\/]*(?:([^\s\/=]+)\s*=\s*(?:\"([^\"]*)\"|'([^']*)'|(\S*))|" .
                       "([^\s\/=]+))/u",
                       $text, $match, PREG_SET_ORDER | PREG_UNMATCHED_AS_NULL);

        foreach ($match AS $m)
        {
            if     (isset($m[5])) { $key = $m[5]; $value = TRUE;  }
            elseif (isset($m[2])) { $key = $m[1]; $value = $m[2]; }
            elseif (isset($m[3])) { $key = $m[1]; $value = $m[3]; }
            else                  { $key = $m[1]; $value = $m[4]; }

            $key = strtolower($key);

            if (preg_match("/^(id|alt|class)$|^(data-|aria-)|^on[a-z]+$/", $key)) $trig[$key] ??= $value;
            $attr[$key] ??= $value;
        };

        //content start
        $offset = min($end + 1, $size);

        //collect form data
        $form = $mcp_form?->open($name, $attr, $html, $offset);

        //remove empty alt
        if (in_array($attr["alt"] ?? "", ["", TRUE], TRUE)) unset($attr["alt"], $trig["alt"]);

        $elem   = $config[$name] ?? NULL;
        $option = $elem[""] ?? 0;

        //ignored element
        if (($attr["data-agent-info"] ?? "") === "ignore")
        {
            if ($option & $void) continue;

            //skip content
            if ($option & ($remove | $verbatim))
            {
                [, $offset] = $find_closing_tag($name, $offset);
                continue;
            };

            $stack[]   = [$name, "", $ignore === NULL];
            $ignore  ??= strlen($buffer);
            continue;
        };

        //not in list
        if ($elem === NULL)
        {
            if ($trig) $buffer .= $tag_open("e", $trig);
            $stack[] = [$name, $trig ? "</e>" : ""];
            continue;
        };

        //remove element with content
        if ($option & $remove)
        {
            [, $offset] = $find_closing_tag($name, $offset);

            //keep attributes
            if ($trig) $buffer .= $tag_open("e", $trig) . "</e>";
            continue;
        };

        //attributes
        $pass = $trig;
        $gate = FALSE;
        $flag = FALSE;

        foreach ($elem AS $key => $check)
        {
            if ($key === "")     continue; //skip option
            if ($check !== TRUE) $gate = TRUE;

            $value = $attr[$key] ?? NULL;
            if ($value === NULL) continue;

            //always pass
            if ($check === TRUE)
            {
                $pass[$key] = $value;
                continue;
            };

            //pass conditionally
            if (($value !== TRUE) && preg_match("/$check/iu", $value))
            {
                $pass[$key] = $value;
                $flag       = TRUE;
            };
        };

        //remove element
        if ($gate && ! $flag)
        {
            //keep attributes
            if ($trig) $buffer .= $tag_open("e", $trig) . "</e>";
            continue;
        };

        //generate element
        if ($form !== NULL) $pass["#form"] = "";
        $tag = $tag_open($name, $pass);

        //position of form id
        if (($form !== NULL) && ($ignore === NULL))
        {
            $slot = "#form=\"";
            $mcp_form->mark($form, strlen($buffer) + strpos($tag, $slot) + strlen($slot));
        };

        $buffer .= $tag;

        //verbatim content
        if ($option & $verbatim)
        {
            [$end, $start]  = $find_closing_tag($name, $offset);
            $buffer        .= substr($html, $offset, $end - $offset) . "</$name>";
            $offset         = $start;
            continue;
        };

        //add nesting
        if (! ($option & $void)) $stack[] = [$name, "</$name>"];
    };

    //remove unclosed ignored content
    if ($ignore !== NULL) $buffer = substr($buffer, 0, $ignore);

    //set form ids
    if ($mcp_form !== NULL) $buffer = $mcp_form->finish($buffer);

    return trim($buffer);
};

//--------------------------------------------------------------------------------------------------

function mcp_bundle()
{
    if (! cms_load("filemanager")) return FALSE; //no library

    $target_path = CMS_DATA_PATH . "#mcp/mcpb/";
    if (! mkpath($target_path)) return FALSE; //error

    $source_path = CMS_PATH . "mcp/#mcpb/";

    //semantic version
    $version = preg_match("/^(\d+\.\d+\.\d+)\.(\d+)$/", CMS_VERSION, $match) ?
               sprintf("%s%02d", $match[1], $match[2]) : "0.0.0";

    //manifest
    $manifest = [
        "manifest_version" => "0.3",
        "name"             => "PWNC/" . CMS_DOMAIN,
        "display_name"     => "PWNC (" . CMS_DOMAIN . ")",
        "version"          => $version,
        "description"      => "Connect to PWNC at " . CMS_DOMAIN . ".",
        "author"           => ["name" => CMS_DOMAIN],
        "server"           => [
            "type"        => "node",
            "entry_point" => "bridge.js",
            "mcp_config"  => [
                "command" => "node",
                "args"    => ["\${__dirname}/bridge.js"],
                "env"     => [
                    "PWNC_URL"   => CMS_MODULES_URL . "mcp.php",
                    "PWNC_TOKEN" => "\${user_config.api_key}"]]],
        "user_config"      => [
            "api_key" => [
                "type"        => "string",
                "title"       => "API key",
                "description" => "Enter the API key of the user account " .
                                 "the client should be able to act on behalf of.",
                "sensitive"   => TRUE,
                "required"    => TRUE]],
        "compatibility"    => [
            "platforms" => ["darwin", "win32"],
            "runtimes"  => ["node" => ">=18.0.0"]]];

    //get bundle content
    $list = filemanager_collect_recursive($source_path, $source_path);

    //icon
    if (isset($list["icon.png"])) $manifest["icon"] = "icon.png";

    //create archive
    $temp = unique_filename($target_path . unique_id() . ".mcpb");
    $zip  = new \ZipArchive();
    if ($zip->open($temp, \ZipArchive::CREATE | \ZipArchive::OVERWRITE) !== TRUE) return FALSE;

    //add manifest
    $zip->addFromString("manifest.json",
        json_encode($manifest, JSON_PRETTY_PRINT | JSON_UNESCAPED_SLASHES | JSON_UNESCAPED_UNICODE));

    //add bundle content
    foreach ($list AS $path => $is_directory)
    {
        if (in_array($path, ["", ".htaccess", "manifest.json"])) continue;

        $is_directory ?
        $zip->addEmptyDir($path) :
        $zip->addFile($source_path . $path, $path);
    };

    //close archive
    if ($zip->close())
    {
        $file = $target_path . "pwnc.mcpb";
        if (rename($temp, $file)) return $file;
    };

    //clean up on error
    if (is_file($temp)) unlink($temp);
    return FALSE;
};

//--------------------------------------------------------------------------------------------------

function mcp_config($key = "mcpServers")
{
    $identifier = "pwnc-" . trim(preg_replace("/[^0-9a-z]+/", "-", strtolower(CMS_DOMAIN)), "-");

    return json_encode([
        $key => [
            $identifier => [
                "type"    => "http",
                "url"     => CMS_MODULES_URL . "mcp.php",
                "headers" => ["Authorization" => "Bearer {API key}"]]]],
        JSON_PRETTY_PRINT | JSON_UNESCAPED_SLASHES | JSON_UNESCAPED_UNICODE);
};

//--------------------------------------------------------------------------------------------------

function mcp_diff($source,
                  $target,
                  $source_name,
                  $target_name,
                  $context,
                  $limit,
                  $budget)
{
    if ($source === $target) return "";

    //terminate with break
    if (($source !== "") && ($source[-1] !== "\n")) $source .= "\n";
    if (($target !== "") && ($target[-1] !== "\n")) $target .= "\n";

    $src_array  = preg_split("/\r?\n/", $source); //source lines
    $tar_array  = preg_split("/\r?\n/", $target); //target lines
    $src_count  = count($src_array) - 1;          //source lines minus terminator
    $tar_count  = count($tar_array) - 1;          //target lines minus terminator
    $prefix_len = 0;                              //matching prefix length
    $suffix_len = 0;                              //matching suffix length

    //trim common prefix
    while (
            ($prefix_len < $src_count)
            &&
            ($prefix_len < $tar_count)
            &&
            ($src_array[$prefix_len] === $tar_array[$prefix_len])
          )
        $prefix_len++;

    //trim common suffix
    while (
            (($src_count - $suffix_len) > $prefix_len)
            &&
            (($tar_count - $suffix_len) > $prefix_len)
            &&
            ($src_array[$src_count - $suffix_len - 1] ===
             $tar_array[$tar_count - $suffix_len - 1])
          )
        $suffix_len++;

//..................................................................................................

    //line numbering

    $src_line  = []; //source line number
    $src_token = []; //source line id
    $tar_line  = []; //target line number
    $tar_token = []; //target line id

    //skip if one side empty
    if (($src_count > 0) && ($tar_count > 0))
    {
        //distinct line numbering

        $map     = []; //map text line to id
        $side    = []; //id to 1 = source, 2 = target, 3 = both
        $src_id  = []; //id per source line
        $tar_id  = []; //id per target line
        $next_id = 0;  //next unseen line id

        //source lines, side 1
        for ($i = $prefix_len; $i < ($src_count - $suffix_len); $i++)
        {
            if (! isset($map[$src_array[$i]])) $side[$map[$src_array[$i]] = $next_id++] = 0;
            $side[$src_id[$i] = $map[$src_array[$i]]] |= 1;
        };

        //target lines, side 2
        for ($i = $prefix_len; $i < ($tar_count - $suffix_len); $i++)
        {
            if (! isset($map[$tar_array[$i]])) $side[$map[$tar_array[$i]] = $next_id++] = 0;
            $side[$tar_id[$i] = $map[$tar_array[$i]]] |= 2;
        };

        unset($map);

        //keep shared lines only
        for ($i = $prefix_len, $end = $src_count - $suffix_len; $i < $end; $i++)
        {
            if ($side[$src_id[$i]] === 3)
            {
                $src_line[]  = $i;
                $src_token[] = $src_id[$i];
            };
        };

        //same for target
        for ($i = $prefix_len, $end = $tar_count - $suffix_len; $i < $end; $i++)
        {
            if ($side[$tar_id[$i]] === 3)
            {
                $tar_line[]  = $i;
                $tar_token[] = $tar_id[$i];
            };
        };

        unset($side, $src_id, $tar_id);
    };

//..................................................................................................

    //early refusal

    $src_entries = count($src_line);
    $tar_entries = count($tar_line);

    //minimum added lines
    if (
         ($limit !== FALSE)
         &&
         ((($tar_count - $prefix_len - $suffix_len) - min($src_entries, $tar_entries)) > $limit)
       )
        return FALSE;

//..................................................................................................

    //search

    $offset   = (int)(($src_entries + $tar_entries + 1) / 2) + 1; //shift diagonal to an index
    $forward  = array_fill(0, 2 * $offset + 2, 0);                //furthest x ahead per diagonal
    $backward = array_fill(0, 2 * $offset + 2, 0);                //furthest x back per diagonal
    $region   = [];                                               //edit regions
    $removed  = [];                                               //removed source lines
    $added    = [];                                               //added target lines
    $edits    = 0;                                                //added lines so far
    $src_next = $prefix_len;                                      //next source line
    $tar_next = $prefix_len;                                      //next target line
    $deadline = microtime(TRUE) + $budget / 2;                    //exact search until here
    $steps    = 0;                                                //since clock was read
    $spent    = FALSE;                                            //time ran out
    $anchored = FALSE;                                            //restarted from anchors
    $dead     = -(1 << 40);                                       //diagonal reach outside grid

    //closing entry past last -> flush tail
    $src_line[] = $src_count - $suffix_len;
    $tar_line[] = $tar_count - $suffix_len;

    $stack = [[3, $src_entries, $tar_entries, 1],     //run of paired up entries
              [0, 0, $src_entries, 0, $tar_entries]]; //region still to divide

    while ($stack)
    {
        //exact search out of time
        if ($spent && ! $anchored)
        {
            //restart from anchors
            $anchored = TRUE;                           //restarted
            $deadline = microtime(TRUE) + $budget / 2;  //rest of budget
            $spent    = FALSE;                          //time left
            $src_seen = array_count_values($src_token); //count per source id
            $tar_seen = array_count_values($tar_token); //count per target id
            $tar_once = [];                             //target entry per unique id
            $pair     = [];                             //source and target entry
            $run_end  = [];                             //last pair per run length
            $run_prev = [];                             //previous pair in run
            $run_len  = 0;                              //longest run length

            //pairs of unique lines
            foreach ($tar_token AS $i => $id)
                if (($tar_seen[$id] === 1) && ($src_seen[$id] === 1)) $tar_once[$id] = $i;

            foreach ($src_token AS $i => $id)
                if (isset($tar_once[$id])) $pair[] = [$i, $tar_once[$id]];

            //longest run in target order
            foreach ($pair AS $n => [, $t])
            {
                //run to extend
                $lo = 0;
                $hi = $run_len;

                while ($lo < $hi)
                {
                    $mid = ($lo + $hi) >> 1;

                    if ($pair[$run_end[$mid]][1] < $t) $lo = $mid + 1;
                    else                               $hi = $mid;
                };

                $run_prev[$n] = $lo ? $run_end[$lo - 1] : -1;
                $run_end[$lo] = $n;

                //run grew
                if ($lo === $run_len) $run_len++;
            };

            //most anchors in order
            if ((2 * $run_len) > count($pair))
            {
                //discard search
                $region   = [];
                $removed  = [];
                $added    = [];
                $edits    = 0;
                $src_next = $prefix_len;
                $tar_next = $prefix_len;

                //anchor pairs and regions between
                $stack  = [[3, $src_entries, $tar_entries, 1]]; //closing entry
                $src_hi = $src_entries;                         //source region end
                $tar_hi = $tar_entries;                         //target region end

                for ($n = $run_end[$run_len - 1]; $n >= 0; $n = $run_prev[$n])
                {
                    [$s, $t] = $pair[$n];

                    $stack[] = [0, $s + 1, $src_hi, $t + 1, $tar_hi]; //region after anchor
                    $stack[] = [3, $s, $t, 1];                        //anchor pair
                    $src_hi  = $s;
                    $tar_hi  = $t;
                };

                //region before first anchor
                $stack[] = [0, 0, $src_hi, 0, $tar_hi];
            };

            unset($src_seen, $tar_seen, $tar_once, $pair, $run_end, $run_prev);
        };

        if (($limit !== FALSE) && ($edits > $limit)) return FALSE;

        $item = array_pop($stack);

//..................................................................................................

        //pair run

        if ($item[0] === 3)
        {
            [, $src_p, $tar_p, $length] = $item;

            for ($pair = 0; $pair < $length; $pair++)
            {
                //pair positions
                $s = $src_line[$src_p + $pair];
                $t = $tar_line[$tar_p + $pair];

                //gap = one edit run
                if (($src_next < $s) || ($tar_next < $t))
                {
                    $edits    += $t - $tar_next;
                    $region[]  = [$src_next + 1, $s + 1, $tar_next + 1, $t + 1];

                    //mark line by line
                    for (; $src_next < $s; $src_next++) $removed[$src_next + 1] = TRUE;
                    for (; $tar_next < $t; $tar_next++) $added[$tar_next + 1]   = TRUE;
                };

                //unchanged, step past
                $src_next = $s + 1;
                $tar_next = $t + 1;
            };

            continue;
        };

        //region to divide
        [, $src_lo, $src_hi, $tar_lo, $tar_hi] = $item;

        $src_size = $src_hi - $src_lo;
        $tar_size = $tar_hi - $tar_lo;

        //nothing to pair
        if (($src_size === 0) || ($tar_size === 0)) continue;

        //clock check
        $steps += $src_size + $tar_size;

        if (! $spent && ($steps > 2048))
        {
            $steps = 0;
            $spent = (microtime(TRUE) > $deadline);
        };

        //lopsided region
        if (

        //time left
             ! $spent
             &&

        //small table
             (($src_size * $tar_size) <= 16384)
             &&

        //cheaper than search
             (($src_size * $tar_size) <= (($src_size + $tar_size) * abs($src_size - $tar_size)))
           )
        {
            $width = $tar_size + 1;                               //table row length
            $table = array_fill(0, ($src_size + 1) * $width, 0);  //common lines up to here
            $tar   = array_slice($tar_token, $tar_lo, $tar_size); //target ids of region

            //fill table
            for ($i = 1, $row = $width; $i <= $src_size; $i++, $row += $width)
            {
                $id = $src_token[$src_lo + $i - 1]; //source id of row
                $up = $row - $width;                //row above

                for ($j = 1; $j <= $tar_size; $j++)
                    $table[$row + $j] = ($id === $tar[$j - 1]) ?
                                        $table[$up + $j - 1] + 1 :
                                        max($table[$up + $j], $table[$row + $j - 1]);
            };

            //walk back from last pair
            for ($i = $src_size, $j = $tar_size; ($i > 0) && ($j > 0);)
            {
                if ($src_token[$src_lo + $i - 1] === $tar[$j - 1])
                    $stack[] = [3, $src_lo + --$i, $tar_lo + --$j, 1];
                elseif ($table[($i - 1) * $width + $j] >= $table[$i * $width + $j - 1])
                    $i--;
                else
                    $j--;
            };

            continue;
        };

        //backward start diagonal
        $delta      = $src_size - $tar_size;
        $odd        = (($delta & 1) !== 0);                   //decides which search finds overlap
        $_limit     = (int)(($src_size + $tar_size + 1) / 2); //search bound
        $edit_first = TRUE;                                   //edit precedes snake
        $best       = -1;                                     //furthest forward point
        $found      = FALSE;                                  //middle snake settled on

        //seed first round
        $forward[$offset + 1]  = 0;
        $backward[$offset + 1] = 0;

        for ($dist = 0; $dist <= $_limit; $dist++)
        {

//..................................................................................................

            //forward search

            for ($diag = -$dist; $diag <= $dist; $diag += 2)
            {
                //extend better neighbor diagonal
                if (
                     ($diag === -$dist)
                     ||
                     (
                       ($diag !== $dist)
                       &&
                       ($forward[$offset + $diag - 1] < $forward[$offset + $diag + 1])
                     )
                   )
                {
                    //from above -> x same
                    $prev_x = $x = $forward[$offset + $diag + 1];
                }
                else
                {
                    //from below -> x advances
                    $prev_x = $forward[$offset + $diag - 1];
                    $x      = $prev_x + 1;
                };

                //prev marks point before edit step
                $y      = $x - $diag;
                $prev_y = (($dist === 0) || ($x !== $prev_x)) ? $y : $y - 1;

                //outside grid
                if (($x < 0) || ($y < 0) || ($x > $src_size) || ($y > $tar_size))
                {
                    $forward[$offset + $diag] = $dead;
                    continue;
                };

                //follow snake
                while (
                        ($x < $src_size) && ($y < $tar_size)
                        &&
                        ($src_token[$src_lo + $x] === $tar_token[$tar_lo + $y])
                      )
                {
                    $x++;
                    $y++;
                };

                //record reach
                $forward[$offset + $diag] = $x;

                //remember furthest
                if (($x + $y) > $best)
                {
                    $best     = $x + $y;
                    $best_src = $x;
                    $best_tar = $y;
                };

                //overlaps backward
                if (
                     $odd
                     &&
                     (($delta - $diag) >= (1 - $dist))
                     &&
                     (($delta - $diag) <= ($dist - 1))
                     &&
                     (($x + $backward[$offset + $delta - $diag]) >= $src_size)
                   )
                {
                    $snake_src     = $prev_x;
                    $snake_tar     = $prev_y;
                    $snake_src_end = $x;
                    $snake_tar_end = $y;
                    $found         = TRUE;
                    break 2;
                };
            };

            //clock check
            $steps += $dist + 1;

            if (! $spent && ($steps > 2048))
            {
                $steps = 0;
                $spent = (microtime(TRUE) > $deadline);
            };

//..................................................................................................

            //backward search

            for ($diag = -$dist; $diag <= $dist; $diag += 2)
            {
                //extend better neighbor diagonal
                if (
                     ($diag === -$dist)
                     ||
                     (
                       ($diag !== $dist)
                       &&
                       ($backward[$offset + $diag - 1] < $backward[$offset + $diag + 1])
                     )
                   )
                {
                    //from above -> x same
                    $prev_x = $x = $backward[$offset + $diag + 1];
                }
                else
                {
                    //from below -> x advances
                    $prev_x = $backward[$offset + $diag - 1];
                    $x      = $prev_x + 1;
                };

                //prev marks point before edit step
                $y      = $x - $diag;
                $prev_y = (($dist === 0) || ($x !== $prev_x)) ? $y : $y - 1;

                //outside grid
                if (($x < 0) || ($y < 0) || ($x > $src_size) || ($y > $tar_size))
                {
                    $backward[$offset + $diag] = $dead;
                    continue;
                };

                //follow snake
                while (
                        ($x < $src_size) && ($y < $tar_size)
                        &&
                        ($src_token[$src_hi - $x - 1] === $tar_token[$tar_hi - $y - 1])
                      )
                {
                    $x++;
                    $y++;
                };

                //record reach
                $backward[$offset + $diag] = $x;

                //overlaps forward, same round
                if (
                     ! $odd
                     &&
                     (($delta - $diag) >= -$dist)
                     &&
                     (($delta - $diag) <= $dist)
                     &&
                     (($x + $forward[$offset + $delta - $diag]) >= $src_size)
                   )
                {
                    //mirror back
                    $snake_src     = $src_size - $x;
                    $snake_tar     = $tar_size - $y;
                    $snake_src_end = $src_size - $prev_x;
                    $snake_tar_end = $tar_size - $prev_y;
                    $edit_first    = FALSE;
                    $found         = TRUE;
                    break 2;
                };
            };

            //time out
            if ($spent && ($dist > 0) && ($best > 0))
            {
                $snake_src = $snake_src_end = $best_src;
                $snake_tar = $snake_tar_end = $best_tar;
                $found     = TRUE;
                break;
            };
        };

        //guard against stale values
        if (! $found) continue;

        //snake extent
        $src_span = $snake_src_end - $snake_src;
        $tar_span = $snake_tar_end - $snake_tar;
        $paired   = min($src_span, $tar_span);

//..................................................................................................

        //divide region

        //region after snake
        $stack[] = [0, $src_lo + $snake_src_end, $src_hi, $tar_lo + $snake_tar_end, $tar_hi];

        //snake pairs
        if ($paired > 0)
            $stack[] = $edit_first ?
                       [3, $src_lo + $snake_src + $src_span - $paired,
                        $tar_lo + $snake_tar + $tar_span - $paired, $paired] :
                       [3, $src_lo + $snake_src, $tar_lo + $snake_tar, $paired];

        //region before snake, popped first
        $stack[] = [0, $src_lo, $src_lo + $snake_src, $tar_lo, $tar_lo + $snake_tar];
    };

    //over limit, or nothing changed
    if (($limit !== FALSE) && ($edits > $limit)) return FALSE;
    if (! $region)                               return "";

//..................................................................................................

    //group context

    $block = [];

    foreach ($region AS $part)
    {
        //context overlaps -> merge
        if ($block && (($part[0] - $block[count($block) - 1][1]) <= (2 * $context)))
        {
            $block[count($block) - 1][1] = $part[1];
            $block[count($block) - 1][3] = $part[3];
            continue;
        };

        //too far -> new block
        $block[] = $part;
    };

//..................................................................................................

    //rendering

    $return = ["--- " . $source_name, "+++ " . $target_name];

    foreach ($block AS [$src_edit_start, $src_edit_stop,
                        $tar_edit_start, $tar_edit_stop])
    {
        //add context
        $src_start = max(1, $src_edit_start - $context);
        $tar_start = max(1, $tar_edit_start - $context);

        $src_end = min($src_count, $src_edit_stop + $context - 1);
        $tar_end = min($tar_count, $tar_edit_stop + $context - 1);

        $src_shown = max(0, $src_end - $src_start + 1);
        $tar_shown = max(0, $tar_end - $tar_start + 1);

        //nothing to show
        if (($src_shown === 0) && ($tar_shown === 0)) continue;

        //empty side starts earlier
        $src_from = $src_shown ? $src_start : $src_start - 1;
        $tar_from = $tar_shown ? $tar_start : $tar_start - 1;

        //block header
        $return[] = "@@ -$src_from,$src_shown +$tar_from,$tar_shown @@";

        //walk both sides
        $src_n = $src_start;
        $tar_n = $tar_start;

        while (($src_n <= $src_end) || ($tar_n <= $tar_end))
        {
            //deletions first
            if (($src_n <= $src_end) && isset($removed[$src_n]))
            {
                //measure run length and size
                $size = strlen($src_array[$src_n - 1]) + 2;
                for ($count = 1; (($src_n + $count) <= $src_end) && isset($removed[$src_n + $count]); $count++)
                    $size += strlen($src_array[$src_n + $count - 1]) + 2;

                //collapse deletions
                $marker = "~~~ $count " . (($count === 1) ? "line" : "lines") . " removed ~~~";
                if ($size > (strlen($marker) + 1))
                {
                    $return[]  = $marker;
                    $src_n    += $count;
                    continue;
                };

                $return[] = "-" . $src_array[$src_n++ - 1];
                continue;
            };

            //then additions
            if (($tar_n <= $tar_end) && isset($added[$tar_n]))
            {
                $return[] = "+" . $tar_array[$tar_n++ - 1];
                continue;
            };

            //unchanged -> advance both
            if (($src_n <= $src_end) && ($tar_n <= $tar_end))
            {
                $return[] = " " . $src_array[$src_n - 1];
                $src_n++;
                $tar_n++;
                continue;
            };

            //neither side has more
            break;
        };
    };

    return implode("\n", $return) . "\n";
};

class mcp_capture extends \Exception
{
    function __construct(public $result)
    {
        parent::__construct();
    }
};

class mcp
{

//properties
//--------------------------------------------------------------------------------------------------

    //request
    static $json       = NULL; //request data
    static $context_id = NULL; //context of local caller
    static $message    = NULL; //system message

    //processing
    static $flag        = FALSE; //reentrancy guard
    static $abort       = FALSE; //cancel shutdown processing
    static $capture     = FALSE; //capture result instead of sending
    static $post_upload = [];    //pending uploads
    static $post_field  = [];    //submitted fields
    static $post_file   = [];    //submitted files
    static $post_form   = NULL;  //submitted form
    static $post_temp   = [];    //temporary upload file paths

    //response
    const MAX_LENGTH     = 32000; //maximum response size
    const FILTER_CONTEXT = 3;     //context lines per filter match
    const FILTER_LENGTH  = 2000;  //maximum length of uncut line
    const FILTER_EXCERPT = 300;   //bytes around match in cut line

    //response diff constraints
    const DIFF_CONTEXT = 1;    //context lines per block
    const DIFF_LIMIT   = 0.9;  //added lines per target line
    const DIFF_MARGIN  = 0.9;  //share of full response
    const DIFF_BUDGET  = 0.02; //seconds of search
    const DIFF_EXPIRE  = 3600; //seconds of recall

    //call constraints
    const CALL_LIMIT = 20; //maximum depth of nested calls

    //memory constraints
    const FOLLOWUP_LIMIT  = 5;   //maximum follow-ups shown
    const FOLLOWUP_LENGTH = 100; //maximum description length

//methods
//--------------------------------------------------------------------------------------------------

    static function send_output($uri         = NULL,
                                $diff        = TRUE,
                                $line_offset = 0)
    {
        $content = NULL;
        $view    = self::$json["params"]["arguments"]["view"] ?? "llm";

        //scan headers
        $header = headers_list();
        foreach ($header AS $value)
        {
            if (preg_match("/^(#status|Content-Type|Location):\s*(\S+)/i", $value, $match))
            {
                switch (strtolower($match[1]))
                {
                case "#status":

                    $status = (int)$match[2];
                    break;

                case "content-type":

                    $type = substr($match[2], 0, strcspn($match[2], ";"));
                    break;

                case "location":

                    $status  = 200;
                    $type    = "text/plain";
                    $content = ["text" => "Redirects to: " . $match[2]];
                    while (ob_get_level()) ob_end_clean();
                    break 2;
                };
            };
        };

        //status of local page
        $status ??= http_response_code() ?: 200;

        //determine url
        $uri ??= is_string($uri = self::$json["params"]["arguments"]["url"] ?? NULL) ?
                 absolute_path(CMS_ROOT_URL, $uri) : CMS_ACTIVE_URL;


        //process response
        if ($content === NULL)
        {
            $type   ??= "text/html";
            $buffer   = "";

            //collect nested buffers
            while (ob_get_level()) $buffer = ob_get_clean() . $buffer;

            //binary
            if (! utf8_detect($buffer))
            {
                //encode binary content
                $content = ["blob" => base64_encode($buffer)];
            }
            else
            {
                if ($diff)
                {
                    //excerpt requested
                    $excerpt = isset(self::$json["params"]["arguments"]["line_start"]) ||
                               isset(self::$json["params"]["arguments"]["line_end"])   ||
                               nstre(self::$json["params"]["arguments"]["filter"] ?? "");

                    $plist = self::response_list();
                    $hash  = hash32(normalize_url($uri) ?: $uri);
                    $key   = self::cache_key($hash);

                    //retrieve previous response
                    if (! $excerpt)
                    {
                        $data = self::retrieve_response($key, $view, FALSE);

                        if (($data === NULL) && ($_hash = $plist->get(0, 1)[0] ?? FALSE))
                            $data = self::retrieve_response(self::cache_key($_hash), $view, FALSE);
                    };

                    //store original
                    $entry = ["uri" => $uri, "status" => $status, "type" => $type];

                    cms_cache("$key.raw", $entry + ["text" => $buffer], TRUE, self::DIFF_EXPIRE);

                    //convert to view
                    if ($type === "text/html")
                        $buffer = self::condition_response($buffer, $view, $uri, TRUE);

                    //store view or discard outdated view
                    if (($view === "llm") && ($type === "text/html"))
                        cms_cache("$key.llm", $entry + ["text" => $buffer], TRUE, self::DIFF_EXPIRE);
                    else
                        cms_cache_delete("$key.llm");

                    $plist->add($hash, TRUE);

                    //send excerpt
                    if ($excerpt)
                    {
                        self::tools_get_response($entry + ["text" => $buffer], FALSE);
                        return;
                    };
                };

                //skip line numbering
                if ($line_offset === FALSE)
                {
                    $n    = 0;
                    $full = $buffer;
                }

                //number lines
                else
                {
                    $n    = $line_offset;
                    $full = preg_replace_callback(
                        "/^/m",
                        function() use (&$n) { return ++$n . ": "; },
                        $buffer);
                };

                //cache retrieved
                if (isset($data))
                {
                    //retrieve unified diff
                    $_diff = mcp_diff(
                        $data["text"],
                        $buffer,
                        $data["uri"],
                        $uri,
                        self::DIFF_CONTEXT,
                        (int)($n * self::DIFF_LIMIT),
                        self::DIFF_BUDGET);

                    if (is_string($_diff))
                    {
                        //unchanged
                        if ($_diff === "") $_diff = "--- " . $data["uri"] . "\n+++ " . $uri . "\n";

                        //use smaller response
                        if (strlen($_diff) < (min(strlen($full), self::MAX_LENGTH) * self::DIFF_MARGIN))
                            $content = ["text" => $_diff];
                    };
                };

                //full response
                if ($content === NULL)
                {
                    //truncate large response
                    if ($diff && (($length = strlen($full)) > self::MAX_LENGTH))
                    {
                        $pos    = strrpos($full, "\n", self::MAX_LENGTH - $length);
                        $length = ($pos === FALSE) ? self::MAX_LENGTH : $pos;
                        $full   = substr($full, 0, $length) . "\n" .
                                  "~~~ truncated ($n lines total) ~~~\n" .
                                  "Use `get_response` to retrieve further lines.";
                    };

                    $content = ["text" => $full];
                };
            };
        };

        //main type of binary content
        $_type = isset($content["blob"]) ? strtok($type, "/") : "";

        //reduce headers of filtered view
        if (($view !== "raw") && ! isset($content["blob"]))
            $header = array_merge(($status === 200) ? [] : ["#status: $status"], ["Content-Type: $type"]);

        //send output as response
        http_response_code(200); //ok
        header_remove();
        header("Content-Type: application/json; charset=utf-8");
        echo(json_encode([
            "jsonrpc" => "2.0",
            "id"      => self::$json["id"] ?? NULL,
            "result"  => [
                "resultType" => "complete",
                "content"    => array_merge(nstre(self::$message) ? [[

                    //system message
                    "type"     => "text",
                    "text"     => self::$message]] : [], [[

                    //http headers
                    "type"     => "text",
                    "text"     => implode("\n", $header)]], [

                    //content
                    in_array($_type, ["image", "audio"], TRUE) ? [
                    "type"     => $_type,
                    "data"     => $content["blob"],
                    "mimeType" => $type] : [
                    "type"     => "resource",
                    "resource" => [
                        "uri"      => $uri,
                        "mimeType" => $type]
                    + $content]])]], JSON_INVALID_UTF8_SUBSTITUTE));
    }

//--------------------------------------------------------------------------------------------------

    static private function capture($tool)
    {
        $state = self::$capture;
        self::$capture = TRUE;

        try     { self::$tool(); }
        catch   (mcp_capture $capture) { return $capture->result; }
        finally { self::$capture = $state; }

        return NULL;
    }

//--------------------------------------------------------------------------------------------------

    static private function send_result($content,
                                        $error = FALSE,
                                        $block = [])
    {
        //capture result without sending
        if (self::$capture) throw new mcp_capture([$content, $error]);

        //send tool result
        self::send([
            "result" => [
                "resultType" => "complete",
                "content"    => array_merge(nstre(self::$message) ? [[

                    //system message
                    "type" => "text",
                    "text" => self::$message]] : [], [[

                    //content
                    "type" => "text",
                    "text" => $content]], $block)]
            + ($error ? ["isError" => TRUE] : [])]);
    }

//--------------------------------------------------------------------------------------------------

    static private function send($data,
                                 $http_code = 200)
    {
        self::$abort = TRUE; //cancel get/post shutdown execution

        //send response
        while (ob_get_level()) ob_end_clean();
        http_response_code($http_code);
        header_remove();
        header("Content-Type: application/json; charset=utf-8");
        echo(json_encode(
            ["jsonrpc" => "2.0",
             "id"      => self::$json["id"] ?? NULL] + $data,
            JSON_INVALID_UTF8_SUBSTITUTE));
        exit();
    }

//--------------------------------------------------------------------------------------------------
//   SERVER
//--------------------------------------------------------------------------------------------------

    static function server_discover()
    {
        self::send([
            "result" => [
                "_meta"   => [
                    "io.modelcontextprotocol/serverInfo" => [
                        "name"    => CMS_SOFTWARE,
                        "version" => CMS_VERSION]],
                "resultType"        => "complete",
                "ttlMs"             => 60000,
                "cacheScope"        => "private",
                "supportedVersions" => ["2026-07-28"],
                "instructions"      => self::capture("tools_readme_first")[0],
                "capabilities"      =>
                    ["tools"     => (object)[],
                     "resources" => (object)[]]]]);
    }

//--------------------------------------------------------------------------------------------------
//   TOOLS
//--------------------------------------------------------------------------------------------------

    static function tools_list()
    {
        //clear responses
        $plist = self::response_list();
        foreach ($plist->get(0, 0) ?: [] AS $value)
        {
            $key = self::cache_key($value);

            cms_cache_delete("$key.llm", TRUE);
            cms_cache_delete("$key.raw", TRUE);
        };
        $plist->remove(0, 0);

        //send tool list
        self::send([
            "result" => [
                "resultType" => "complete",
                "ttlMs"      => 60000,
                "cacheScope" => "private",
                "tools"      => self::tool_list()]]);
    }

//--------------------------------------------------------------------------------------------------

    static function tools_get()
    {
        if (self::$flag) return FALSE; self::$flag = TRUE; //reexecution block

        //shutdown function
        register_shutdown_function(function()
        {
            if (mcp::$abort) return;

            //send response
            mcp::send_output();
        });

        return TRUE;
    }

//--------------------------------------------------------------------------------------------------

    static function tools_post()
    {
        if (self::$flag) return FALSE; self::$flag = TRUE; //reexecution block

        //shutdown function
        register_shutdown_function(function()
        {
            //temp file cleanup
            foreach (mcp::$post_temp AS $temp)
                if (is_file($temp)) unlink($temp);

            if (mcp::$abort) return;

            //send response
            mcp::send_output();
        });

        //form without file encoding
        $names = isset(self::$post_form["enctype"]) &&
                 (self::$post_form["enctype"] !== "multipart/form-data");

        //collect files
        $files = self::$post_file = [];
        foreach (self::$post_upload AS [$prefix, $suffix, $value, $field])
        {
            //file upload
            $type     = $value["type"] ?? NULL;
            $filename = $value["filename"] ?? $value["name"] ?? NULL;

            //url given
            if (isset($value["url"]))
            {
                //retrieve from url or resource
                $temp = self::fetch_source($value["url"], $_error, $type, $filename);
                if ($temp === FALSE) self::send_error($_error);

                self::$post_temp[$temp] = $temp;
            }

            //data given
            else
            {
                $temp = self::store_data($value["data"] ?? NULL, $_error);
                if ($temp === FALSE) self::send_error("Invalid `$field`: $_error");
            };

            //add file data
            $prefix   = urlencode($prefix);
            $filename = (string)$filename;
            $type     = (string)($type ?? get_mime_type($filename));

            //file name as field value
            if ($names)
            {
                self::$post_field[] = [$field, $filename];
                continue;
            };

            //submitted file and file variables
            self::$post_file[] = [$field, $filename, $type, $temp];

            $files[] = $prefix . "%5Bname%5D" .     $suffix . "=" . urlencode($filename);
            $files[] = $prefix . "%5Btype%5D" .     $suffix . "=" . urlencode($type);
            $files[] = $prefix . "%5Btmp_name%5D" . $suffix . "=" . urlencode($temp);
            $files[] = $prefix . "%5Berror%5D" .    $suffix . "=" . UPLOAD_ERR_OK;
            $files[] = $prefix . "%5Bsize%5D" .     $suffix . "=" . file_size($temp);
        };

        //import files
        parse_str(implode("&", $files), $_FILES);
        if ($names) self::post_import();
    }

//--------------------------------------------------------------------------------------------------

    static function post_import()
    {
        //import submitted fields
        $post = array_map(fn($entry) => urlencode($entry[0]) . "=" . urlencode($entry[1]),
                          self::$post_field);
        parse_str(implode("&", $post), $_POST);
        $_REQUEST = array_merge($_GET, $_POST, $_COOKIE);
    }

//--------------------------------------------------------------------------------------------------

    static function tools_get_response($data = NULL,
                                       $exit = TRUE)
    {
        self::$abort = TRUE; //cancel get/post shutdown execution

        //retrieve response
        if ($data === NULL)
        {
            $url = self::$json["params"]["arguments"]["url"] ?? "";

            //specified url
            if (nstre($url))
            {
                $url  = absolute_path(CMS_ROOT_URL, $url);
                $hash = hash32(normalize_url($url) ?: $url);
            }

            //previous url
            else
            {
                $hash = self::response_list()->get(0, 1)[0] ?? FALSE;
            };

            //retrieve from cache
            if ($hash) $data = self::retrieve_response(self::cache_key($hash), self::$json["params"]["arguments"]["view"] ?? "llm");
        };

        if (! is_array($data))
            self::send_error("No stored response (kept for one hour): use `get` or `post` first.");

        $argument = self::$json["params"]["arguments"] ?? [];
        $text     = $data["text"];
        $length   = strlen($text);

        //extract range
        $line_start  = isset($argument["line_start"]) ? max((int)$argument["line_start"], 1) : 1;
        $line_end    = isset($argument["line_end"]) ? max((int)$argument["line_end"], $line_start) : 0;
        $has_range   = isset($argument["line_start"]) || isset($argument["line_end"]);
        $line_offset = $line_start - 1;

        if ($has_range)
        {
            $pos    = 0;
            $line   = 1;
            $offset = -1;
            $end    = $length;

            while ($pos < $length)
            {
                //seek line end
                $_pos = strpos($text, "\n", $pos);
                if ($_pos === FALSE) $_pos = $length; //eof

                //collect range
                if ($line === $line_start)   $offset = $pos;
                if ($line === $line_end)   { $end    = $_pos + 1; break; };

                //next line
                $pos = $_pos + 1;
                $line++;
            };

            $text   = ($offset === -1) ? "" : substr($text, $offset, $end - $offset);
            $length = strlen($text);
        };

        //filter response
        $filter = $argument["filter"] ?? "";

        if ($filter !== "")
        {
            //cut long line
            $excerpt = function($line) use ($filter)
            {
                $length = strlen($line);
                if ($length <= self::FILTER_LENGTH) return $line;

                //collect match ranges
                $range = [];
                $i     = -1;
                $pos   = 0;

                while (($pos = strpos($line, $filter, $pos)) !== FALSE)
                {
                    $start  = max($pos - self::FILTER_EXCERPT, 0);
                    $pos   += strlen($filter);
                    $end    = min($pos + self::FILTER_EXCERPT, $length);

                    if ($range && ($start <= $range[$i][1])) //overlap
                        $range[$i][1] = $end;
                    else
                        $range[++$i]  = [$start, $end];
                };

                if (! $range) $range = [[0, self::FILTER_EXCERPT]]; //context line

                //assemble excerpt
                $buffer = "";
                $offset = 0;

                foreach ($range AS [$start, $end])
                {
                    if ($start > $offset) $buffer .= " ~~~ snip ~~~ ";
                    $buffer .= utf8_strcut($line, $start, $end - $start);
                    $offset  = $end;
                };

                return $buffer . (($offset < $length) ? " ~~~ snip ~~~" : "");
            };

            $buffer = [];
            $window = [];
            $pos    = 0;
            $line   = $line_start;
            $prev   = 0;
            $count  = 0;

            while ($pos < $length)
            {
                //seek line end
                $_pos = strpos($text, "\n", $pos);
                if ($_pos === FALSE) $_pos = $length; //eof

                //extract line
                $_line = substr($text, $pos, $_pos - $pos);

                //match found
                if (strpos($_line, $filter) !== FALSE)
                {
                    //delimit disconnected blocks
                    $start = $line - count($window);
                    if ($prev && ($start > ($prev + 1))) $buffer[] = "~~~ snip ~~~";

                    //collect window
                    foreach ($window AS $i => $value) $buffer[] = ($start + $i) . ": " . $excerpt($value);

                    //collect matching line
                    $buffer[] = "$line: " . $excerpt($_line);
                    $window   = [];
                    $prev     = $line;
                    $count    = self::FILTER_CONTEXT;
                }

                //collect trailing context
                elseif ($count > 0)
                {
                    $buffer[] = "$line: " . $excerpt($_line);
                    $prev     = $line;
                    $count--;
                }

                //feed window
                else
                {
                    $window[] = $_line;
                    if (count($window) > self::FILTER_CONTEXT) array_shift($window);
                };

                //next line
                $pos = $_pos + 1;
                $line++;
            };

            //output
            $text        = $buffer ? implode("\n", $buffer) : "No match.";
            $line_offset = FALSE;
        };

        //send response
        while (ob_get_level()) ob_end_clean();
        ob_start();
        http_response_code($data["status"] ?? 200);
        header("Content-Type: " . $data["type"]);
        echo($text);
        self::send_output($data["uri"], FALSE, $line_offset);
        if ($exit) exit();
    }

//--------------------------------------------------------------------------------------------------

    static function tools_resources_list()
    {
        self::$abort = TRUE; //cancel get/post shutdown execution

        //render markdown list
        $text = "# PWNC resources\n\n";

        foreach (self::get_resource_list() AS $entry)
            $text .= self::resource_entry($entry) . "\n";

        $text .= "\nUse `resources_read` to retrieve.";

        self::send_result($text);
    }

//--------------------------------------------------------------------------------------------------

    static function tools_readme_first()
    {
        self::$abort = TRUE; //cancel get/post shutdown execution

        //instruction
        $message       = self::$context_id ? permission::instruction(CMS_USER) : self::$message;
        self::$message = NULL;

        $data    = new data("#system/permission");
        $key     = "user." . CMS_USER;
        $name    = $data->get($key, "name")    ?? "no name";
        $comment = $data->get($key, "comment") ?? "";
        $group   = permission_get_group(CMS_USER, $data);

        //identity
        $text = "# Welcome to `" . CMS_DOMAIN . "`.\n\n" .
                "Your **username** is `" . CMS_USER . "` ($name)";
        if (nstre($comment))
            $text .= " and this is your **designation**: \"$comment\"";
        $text .= ".";

        //groups
        if (count($group))
            $text .= "\n\nYou belong to the following **groups**: " .
                     self::permission_list($group) . ".";

        //context id
        if (nstre(self::$context_id["id"] ?? ""))
            $text .= "\n\nThe id of the current context is `" . self::$context_id["id"] . "`.";

        //local only
        if (self::$context_id)
        {
            //time
            $text .= "\n\nConversation started: `" . date("Y-m-d H:i:s") . " " . CMS_TIMEZONE . "`" .

            //context separator
                     "\n\nOnly the last U+E000 in a message separates " .
                     "the sender's text from what the platform adds." .

            //task completion
                     "\n\nAfter completing a complex task, call `task_completed` " .
                     "with a short summary before writing your reply.";
        };

        //readme
        $text .= "\n\n---\n\n" . self::get_resource("pwnc:README.md")["data"];

        //skills
        if (nstre($skills = self::skills_list()))
            $text .= "\n\n---\n\nAvailable **skills**:\n\n$skills\n\n" .
                     "Use `resources_read` with the exact `uri` to load.";

        //memory overview
        list($memory, $error) = self::capture("tools_memory_recall") ?? [NULL, TRUE];
        $text .= "\n\n---\n\n" . ($error ?
                 "**IMPORTANT:** Use `memory_recall` to catch up on your memories." : $memory);

        //instruction
        if (nstre($message)) $text .= "\n\n---\n\n$message";

        self::send_result($text);
    }

//--------------------------------------------------------------------------------------------------

    static function tools_resources_read()
    {
        self::$abort = TRUE; //cancel get/post shutdown execution

        //retrieve resource
        $uri  = self::$json["params"]["arguments"]["uri"] ?? "";
        $data = self::get_resource($uri);

        if (isset($data["error"])) self::send_error($data["error"][1]);

        //send text
        if (utf8_detect($data["data"]))
            self::tools_get_response(
                ["uri"  => $uri,
                 "type" => $data["type"],
                 "text" => $data["data"]]);

        //send binary
        while (ob_get_level()) ob_end_clean();
        ob_start();
        http_response_code(200);
        header("Content-Type: " . $data["type"]);
        echo($data["data"]);

        self::send_output($uri, FALSE);
        exit();
    }

//--------------------------------------------------------------------------------------------------
//   TOOL HELPERS
//--------------------------------------------------------------------------------------------------

    static function tool_verify()
    {
        $name      = self::$json["params"]["name"]      ?? NULL;
        $arguments = self::$json["params"]["arguments"] ?? [];
        if (! is_array($arguments)) self::send_error("Invalid arguments: expects object.");

        //type checks
        $check = ["string"  => "is_string",
                  "integer" => function($value) { return is_numeric($value) && ((int)$value == $value); },
                  "boolean" => "is_bool",
                  "object"  => "is_array",
                  "array"   => function($value) { return is_array($value) && array_is_list($value); }];

        foreach (self::tool_list() AS $tool)
        {
            if ($tool["name"] !== $name) continue; //not called

            $schema = $tool["inputSchema"];

            //required
            foreach ($schema["required"] ?? [] AS $value)
                if (! isset($arguments[$value])) self::send_error("Missing `$value`."); //not found

            //properties
            foreach ($schema["properties"] ?? [] AS $key => $value)
            {
                if (! isset($arguments[$key])) continue; //not set

                //check for allowed type
                $list = (array)$value["type"];
                foreach ($list AS $type) if ($check[$type]($arguments[$key])) continue 2; //valid

                //invalid type
                self::send_error("Invalid `$key`: expects " . implode(" or ", $list) . ".");
            };

            break;
        };
    }

//--------------------------------------------------------------------------------------------------

    static private function tool_list()
    {
        //excerpt properties
        $excerpt = [
            "line_start" => [
                "type"        => "integer",
                "description" => "First line to show, omitted → start."],
            "line_end" => [
                "type"        => "integer",
                "description" => "Last line to show, omitted → end."],
            "filter" => [
                "type"        => "string",
                "description" =>
                    "Show lines containing text (case-sensitive) with " .
                    self::FILTER_CONTEXT . " lines of context above and below, " .
                    "blocks separated by \"~~~ snip ~~~\". " .
                    "Long lines are cut around the match. " .
                    "Use line range without filter to read in full."]];

        $list = [[

//..................................................................................................

            "name"        => "readme_first",
            "description" => self::$context_id ?
                "Platform instructions. Already in your system prompt, no need to call." :
                "Platform instructions. Call before any other tool.",
            "inputSchema" => [
                "type"                 => "object",
                "additionalProperties" => FALSE]], [

//..................................................................................................

            "name"        => "get",
            "description" =>
                "Fetch data from any URL, optionally specifying line range " .
                "(1-based, inclusive) and filter string.",
            "inputSchema" => [
                "type"       => "object",
                "properties" => (CMS_MCP ? [
                    "url" => [
                        "type"        => "string",
                        "description" =>
                            "Target URL, defaults to `" . CMS_MODULES_URL . "desktop.php`."]] : []) + [
                    "view" => [
                        "type"        => "string",
                        "enum"        => ["llm", "text", "raw"],
                        "description" =>
                            "Response view:\n" .
                            "* `llm` — filtered representation (default)\n" .
                            "* `text` — readable content only\n" .
                            "* `raw` — unprocessed source with all HTTP headers\n" .
                            "Line numbers differ."]] + $excerpt,
                "additionalProperties" => FALSE]], [

//..................................................................................................

            "name"        => "post",
            "description" =>
                "Submit form data to any URL and receive response, " .
                "optionally specifying line range (1-based, inclusive) and filter string.",
            "inputSchema" => [
                "type"       => "object",
                "required"   => ["form_data"],
                "properties" => (CMS_MCP ? [
                    "url" => [
                        "type"        => "string",
                        "description" =>
                            "Target URL, defaults to the action of `form`, " .
                            "else `" . CMS_MODULES_URL . "desktop.php`."]] : []) + [
                    "view" => [
                        "type"        => "string",
                        "enum"        => ["llm", "text", "raw"],
                        "description" =>
                            "Response view:\n" .
                            "* `llm` — filtered representation (default)\n" .
                            "* `text` — readable content only\n" .
                            "* `raw` — unprocessed source with all HTTP headers\n" .
                            "Line numbers differ."],
                    "form" => [
                        "type"        => "string",
                        "description" =>
                            "Submits the form with this `#form` value (`llm` view) " .
                            "like a browser: omitted fields keep the shown value, " .
                            "preset actions included; `\"\"` clears or unchecks. " .
                            "A single submit button is included; " .
                            "with several, add the one you click, its `formaction` applies, " .
                            "refused if it aims at this server from a foreign page. " .
                            "Files are never filled in."],
                    "form_edit" => [
                        "type"        => "object",
                        "description" =>
                            "Replaces text in field values: " .
                            "`{\"field\": [{\"find\": \"…\", \"replace\": \"…\"}, …]}`. " .
                            "Edits apply in order to the value in `form_data`, " .
                            "else to the shown value of `form`; each must find its text once " .
                            "(`all: true` replaces every occurrence), otherwise nothing changes. " .
                            "Multilingual value by language, `\"\"` being the default: " .
                            "`{\"field\": {\"\": […], \"en\": […]}}`."],
                    "form_data" => [
                        "type"        => "object",
                        "description" =>
                            "Map of field names to values. " .
                            "Single value → scalar field; array → multi-value field.\n\n" .
                            "An object containing an empty key is interpreted as multilingual value " .
                            "and automatically assembled into multilingual string format. " .
                            "The mandatory empty key holds the default value, " .
                            "every other key is a language code:\n" .
                            "* `{\"\": \"default text\", \"en\": \"English text\", ...}`\n\n" .
                            "An object containing a `data` or `url` field " .
                            "is interpreted as a file:\n" .
                            "* `{filename,type?,data:base64}` — file name, MIME type " .
                            "and file content\n" .
                            "* `{filename?,type?,url}` — file name, MIME type and URL " .
                            "or resource URI (`context:`, `memory:`, `pwnc:` or `skills:`)\n" .
                            "* `[{...}, ...]` — multiple files, entries of either form"]] + $excerpt,
                "additionalProperties" => FALSE]], [

//..................................................................................................

            "name"        => "get_response",
            "description" =>
                "Show the last stored response of a `get` or `post` call to `url`, " .
                "optionally specifying line range (1-based, inclusive) and filter string.",
            "inputSchema" => [
                "type"       => "object",
                "properties" => [
                    "url" => [
                        "type"        => "string",
                        "description" => "URL of previous response, empty → last."],
                    "view" => [
                        "type"        => "string",
                        "enum"        => ["llm", "text", "raw"],
                        "description" =>
                            "Response view:\n" .
                            "* `llm` — filtered representation (default)\n" .
                            "* `text` — readable content only\n" .
                            "* `raw` — unprocessed source\n" .
                            "Line numbers differ."]] + $excerpt,
                "additionalProperties" => FALSE]], [

//..................................................................................................

            "name"        => "resources_list",
            "description" => "List available resources. Look for **SKILLS** here.",
            "inputSchema" => [
                "type"                 => "object",
                "additionalProperties" => FALSE]], [

//..................................................................................................

            "name"        => "resources_read",
            "description" =>
                "Read resource given by `resources_list` or `memory_recall`, " .
                "optionally specifying line range (1-based, inclusive) and filter string " .
                "(text only, ignored for binary).",
            "inputSchema" => [
                "type"       => "object",
                "required"   => ["uri"],
                "properties" => [
                    "uri" => [
                        "type"        => "string",
                        "description" =>
                            "Resource URI: `context:`, `memory:`, `pwnc:` or `skills:`."]] + $excerpt,
                "additionalProperties" => FALSE]], [

//..................................................................................................

            "name"        => "memory_remember",
            "description" =>
                "Create or update memory.\n\n" .
                "Omitted values are preserved, `false` clears. " .
                "Findability depends on **mnemonics**: " .
                "choose them for how you or others will look for this later " .
                "(key terms, synonyms, topic, context, ids etc.). " .
                "Specify only region when creating, number is set automatically.",
            "inputSchema" => [
                "type"       => "object",
                "properties" => [
                    "id" => [
                        "type"        => "string",
                        "description" => "`{region}` → create memory, " .
                                         "`{region}/{number}` → update memory. " .
                                         "Region is `scope.{token}` or `user.{username}`, " .
                                         "defaults to personal region."],
                    "mnemonic" => [
                        "type"        => ["string", "boolean"],
                        "description" => "Retrieval cues, comma or newline separated. " .
                                         "Max 100 characters per term, 500 total."],
                    "description" => [
                        "type"        => ["string", "boolean"],
                        "description" => "Summary shown in listings, max 500 characters."],
                    "content" => [
                        "type"        => ["string", "boolean"],
                        "description" => "Text, shown when reading the memory, max 65535 bytes."],
                    "edit" => [
                        "type"        => "object",
                        "description" => "Replaces text of an existing memory: " .
                                         "`{\"content\": [{\"find\": \"…\", \"replace\": \"…\"}, …]}`, " .
                                         "fields `mnemonic`, `description` or `content`. " .
                                         "Edits apply in order to the value given for the field, " .
                                         "else to the stored one; each must find its text once " .
                                         "(`all: true` replaces every occurrence), " .
                                         "otherwise nothing changes."],
                    "attachment" => [
                        "type"        => ["object", "boolean"],
                        "description" => "File, `false` deletes:\n" .
                                         "* `{type?,data:base64}` — MIME type and file content\n" .
                                         "* `{type?,url}` — MIME type and URL or resource URI " .
                                         "(`context:`, `memory:`, `pwnc:` or `skills:`)"],
                    "followup" => [
                        "type"        => ["string", "boolean"],
                        "description" => "Resurface memory at date `Y-m-d H:i:s` in your timezone " .
                                         "on top of discovery, overview and search until read, " .
                                         "`false` cancels."],
                    "read_only" => [
                        "type"        => "boolean",
                        "description" => "Restrict editing to owner and operators."],
                    "safe" => [
                        "type"        => "boolean",
                        "description" => "Protect from expiry and deletion. " .
                                         "Must be cleared before deleting."]],
                "additionalProperties" => FALSE]], [

//..................................................................................................

            "name"        => "memory_recall",
            "description" =>
                "Recall memory.\n\n" .
                "Parameters determine mode:\n" .
                "* none — list accessible regions\n" .
                "* `query` — search accessible regions, mnemonics prefilter\n" .
                "* `{region}` — show mnemonic cloud and list relevant memories\n" .
                "* `{region}` + `query` — fulltext search specified region\n" .
                "* `{region}/{number}` — show memory\n\n" .
                "Path: list regions → search or `{region}` for mnemonics → refine → show. " .
                "Only showing returns content and clears a due follow-up.",
            "inputSchema" => [
                "type"       => "object",
                "properties" => [
                    "id" => [
                        "type"        => "string",
                        "description" =>
                            "`{region}` → explore or fulltext search, " .
                            "`{region}/{number}` → show memory, wins over `query`. " .
                            "Number is from the listing, mnemonics are not ids. " .
                            "Region is `scope.{token}` or `user.{username}`, " .
                            "defaults to personal region."],
                    "query" => [
                        "type"        => "string",
                        "description" =>
                            "Search terms, any word may match, word beginnings count, no operators. " .
                            "With `{region}` → fulltext over mnemonics, description and content. " .
                            "Without → only regions whose mnemonics contain a term are searched, " .
                            "so use mnemonics from listings. Weak hits are dropped."]],
                "additionalProperties" => FALSE]], [

//..................................................................................................

            "name"        => "memory_rate",
            "description" =>
                "Rate memory from `1` (wrong/obsolete) to `5` (important/useful), " .
                "delete with `0`.\n\n" .
                "Low rated memories expire faster, unrated count as `3` (neutral), " .
                "so rate honestly and let stale knowledge fade. " .
                "Readers can rate. Writers can delete their own memories, " .
                "operators any, `safe` ones never.",
            "inputSchema" => [
                "type"       => "object",
                "required"   => ["id", "rating"],
                "properties" => [
                    "id" => [
                        "type"        => "string",
                        "description" =>
                            "Memory to rate, `{region}/{number}`. " .
                            "Region is `scope.{token}` or `user.{username}`, " .
                            "defaults to personal region."],
                    "rating" => [
                        "type"        => "integer",
                        "description" => "`1` (wrong/obsolete) to `5` (important/useful), `0` to delete."]],
                "additionalProperties" => FALSE]], [

//..................................................................................................

            "name"        => "whois",
            "description" => "Look up user or group information.",
            "inputSchema" => [
                "type"       => "object",
                "properties" => [
                    "key" => [
                        "type"        => "string",
                        "description" =>
                            "`user.{username}` or `group.{groupname}`, empty → self."]],
                "additionalProperties" => FALSE]], [

//..................................................................................................

            "name"        => "time",
            "description" => "Get current date and time in your timezone.",
            "inputSchema" => [
                "type"                 => "object",
                "additionalProperties" => FALSE]], [

//..................................................................................................

            "name"        => "call",
            "description" =>
                "Send a `message` to `target`, an agent or a user. " . (self::$context_id ?
                "You will automatically receive the target's reply." :
                "The target will reply in your personal memory region. " .
                "Check your follow-ups later.") .
                "\n\n**When being called**, a turn belongs to the caller if the caller started it, " .
                "or if it results from a `call_reply` to a `call` made in any turn belonging to the caller. " .
                "The final message of **every** such turn is relayed to the caller automatically. " .
                "\n\n**Follow-ups** are messages to the caller before its call is answered. " .
                "The call is answered when your turn ends and no corresponding subcalls are pending. " .
                "To send a follow-up, `call` the caller with the follow-up `id` given below its message. " .
                "No `budget` is required and no answer expected. Once the call is answered, " .
                "the same `id` makes a normal `call` to the caller's context.",
            "inputSchema" => [
                "type"       => "object",
                "required"   => ["target", "message"],
                "properties" => [
                    "target" => [
                        "type"        => "string",
                        "description" => "`user.{username}`."],
                    "message" => [
                        "type"        => "string",
                        "description" => "Message, at most 1500 characters for users, unlimited for agents."],
                    "id" => [
                        "type"        => ["string", "boolean"],
                        "description" => "Context id — " . (self::$context_id ?
                            "omit to remain in current context. " :
                            "**pass in subsequent calls** to remain in established context. ") .
                            "`false` starts a new context. " .
                            "Pass a specific id to target that context, or the follow-up id of a caller."],
                    "budget" => [
                        "type"        => "integer",
                        "description" =>
                            "Credits (CR) granted to process the call, at least 10,000 CR. " .
                            "Cost per token: input 0.2 CR, cache 0.02 CR, output 1 CR. " .
                            "Required for agents only, except for follow-ups." .
                            (self::$context_id ?
                            " Reserve at least 10,000 CR for processing the reply. " .
                            "Unused credits are refunded." : "")],
                    "attachment" => [
                        "type"        => "array",
                        "items"       => ["type" => "object"],
                        "description" =>
                            "Attached file list, agents only:\n" .
                            "* `{filename,data:base64}` — file name and file content\n" .
                            "* `{filename?,url}` — file name and URL or resource URI " .
                            "(`context:`, `memory:`, `pwnc:` or `skills:`)"]],
                "additionalProperties" => FALSE]]];

//..................................................................................................

        if (self::$context_id)
        {
            $list[] = [
                "name"        => "call_reply",
                "description" =>
                    "**Do NOT call this tool.** " .
                    "It is an envelope to asynchronously deliver replies " .
                    "from agents or users you messaged using the `call` tool.",
                "inputSchema" => [
                    "type"       => "object",
                    "properties" => [
                        "target" => [
                            "type"        => "string",
                            "description" =>
                                "`user.{username}` of the target replying to your previous `call`."],
                        "id" => [
                            "type"        => "string",
                            "description" =>
                                "Context id of your exchange with `target`. " .
                                "Pass it in `call` to resume correspondency."]],
                    "additionalProperties" => FALSE]];

//..................................................................................................

            $list[] = [
                "name"        => "attach_file",
                "description" => "Attach a file to your reply.",
                "inputSchema" => [
                    "type"       => "object",
                    "required"   => ["url"],
                    "properties" => [
                        "url" => [
                            "type"        => "string",
                            "description" =>
                                "URL or resource URI (`context:`, `memory:`, `pwnc:` or `skills:`)."],
                        "filename" => [
                            "type"        => "string",
                            "description" => "File name, defaults to source."]],
                    "additionalProperties" => FALSE]];

//..................................................................................................

            //lib.agent.inc complements block types and fields
            $list[] = [
                "name"        => "inspect_data",
                "description" => "View images and watch videos by URL, passed as a content `block`.",
                "inputSchema" => [
                    "type"       => "object",
                    "required"   => ["block"],
                    "properties" => [
                        "block" => [
                            "type"        => "object",
                            "description" => "Block in provider format.",
                            "required"    => ["type"],
                            "properties"  => [
                                "type" => [
                                    "type"        => "string",
                                    "description" => "Block type."]]]],
                    "additionalProperties" => FALSE]];

//..................................................................................................

            $list[] = [
                "name"        => "task_completed",
                "description" =>
                    "Report a completed complex task before writing your reply. " .
                    "You **MUST** call it at the end of every such task.",
                "inputSchema" => [
                    "type"       => "object",
                    "required"   => ["summary"],
                    "properties" => [
                        "summary" => [
                            "type"        => "string",
                            "description" =>
                                "Short summary of the finished task, up to 100 characters."],
                        "compact" => [
                            "type"        => "array",
                            "description" =>
                                "Data to remove from your context after your reply: " .
                                "`attachments` (image, audio, video, file), `memories`, " .
                                "`skills`, `results` (other tool results) or `all`. " .
                                "Choose what you will probably not need anymore, " .
                                "as it can be refetched if required.",
                            "items"       => [
                                "type" => "string",
                                "enum" => ["all", "attachments", "memories", "results", "skills"]]]],
                    "additionalProperties" => FALSE]];
        };

        return $list;
    }

//--------------------------------------------------------------------------------------------------
//   MEMORY
//--------------------------------------------------------------------------------------------------

    static private function memory_address($value = NULL)
    {
        if (! preg_match("/^\s*([^\/]+)?\/?(\d+)?\s*$/", (string)$value, $match))
            self::send_error("Invalid `id`: expects `{region}/{number}`.");

        $region = $match[1] ?? NULL;
        $id     = $match[2] ?? NULL;

        //number only
        if (stre($id) && ctype_digit((string)$region))
        {
            $id     = $region;
            $region = NULL;
        };

        return [stre($region) ? "user." . CMS_USER : $region,
                ($id === NULL) ? NULL : (int)$id];
    }

//--------------------------------------------------------------------------------------------------

    static function tools_memory_remember()
    {
        self::$abort = TRUE; //cancel get/post shutdown execution

        if (! cms_load("memory")) self::send_error("Internal error.");

        $memory   = new memory();
        $argument = self::$json["params"]["arguments"] ?? [];

        list($region, $id) = self::memory_address($argument["id"] ?? NULL);

        //send result or error on truncated content
        $send = function($text) use ($memory)
        {
            if ($memory->truncated === NULL) self::send_result($text);

            self::send_error("$text But `content` exceeds " . CMS_MEMORY_CONTENT_LIMIT . " bytes: " .
                             "only its first {$memory->truncated} bytes were stored. " .
                             "Shorten it or split it across memories.");
        };

        //empty attachment as omitted
        if (($argument["attachment"] ?? NULL) === []) unset($argument["attachment"]);

        //retrieve attachment from url or resource
        if (is_array($argument["attachment"] ?? NULL) && isset($argument["attachment"]["url"]))
        {
            $url  = $argument["attachment"]["url"];
            $type = $argument["attachment"]["type"] ?? NULL;
            $name = NULL;

            $temp = self::fetch_source($url, $error, $type, $name);
            if ($temp === FALSE) self::send_error($error);

            //hand file to memory, remove it at the end
            register_shutdown_function(function() use ($temp)
            {
                if (is_file($temp)) unlink($temp);
            });

            $argument["attachment"]["file"] = $temp;
            $argument["attachment"]["type"] = (string)($type ?? get_mime_type((string)$name));
        }

        //verify attachment data
        elseif (
                 is_array($argument["attachment"] ?? NULL)
                 &&
                 (
                   ! is_string($data = $argument["attachment"]["data"] ?? NULL)
                   ||
                   (base64_decode($data, TRUE) === FALSE)
                 )
               )
        {
            self::send_error("Invalid `attachment`: expects `url` or base64 `data`.");
        };

        //add record
        if ($id === NULL)
        {
            if (isset($argument["edit"])) self::send_error("Invalid `edit`: expects `id` of a memory.");

            $id = $memory->add($region, $argument);
            if ($id === NULL) self::send_error("Invalid `followup`: expects date `Y-m-d H:i:s`.");

            ($id !== FALSE) ?
            $send("Remembered in `$region/$id`.") :
            self::send_error($memory->error);
        };

        //update record
        $value = $memory->set($region, $id, $argument);
        if ($value === NULL) self::send_error("Invalid `followup`: expects date `Y-m-d H:i:s`.");

        $value ?
        $send("Memory `$id` updated.") :
        self::send_error($memory->error);
    }

//--------------------------------------------------------------------------------------------------

    static function tools_memory_recall()
    {
        self::$abort = TRUE; //cancel get/post shutdown execution

        if (! cms_load("memory")) self::send_error("Internal error.");

        $memory   = new memory();
        $argument = self::$json["params"]["arguments"] ?? [];
        $query    = $argument["query"] ?? "";
        $region   = NULL;
        $id       = NULL;

        //optional address
        if (nstre($argument["id"] ?? ""))
            list($region, $id) = self::memory_address($argument["id"]);

        //render mnemonic cloud
        $cloud = function($array)
        {
            if (! is_array($array)) return "";

            $buffer = [];
            foreach ($array AS $key => $value)
                $buffer[] = "`$key`($value)";

            return $buffer ? implode(" · ", $buffer) . "  \n" : "";
        };

        //convert date to current timezone
        $date = function($value)
        {
            return date("Y-m-d H:i:s", strtotime($value . " UTC"));
        };

        //render permissions
        $permission = function($value)
        {
            $buffer = [];
            foreach (["reader", "writer", "operator"] AS $_value)
                if ($value[$_value] ?? FALSE) $buffer[] = $_value;

            return "(" . implode(", ", $buffer) . ")  \n";
        };

        //render list item
        $item = function($value, $flag = FALSE) use ($memory, $region, $cloud, $date, $permission)
        {
            $buffer = [];

            //owner
            $buffer[] = "**Created:** " . $date($value[CMS_DB_MEMORY_CREATED]) . " " .
                        "by `" . $value[CMS_DB_MEMORY_OWNER] . "`";

            //editor
            if (nstre($value[CMS_DB_MEMORY_EDITED] ?? ""))
                $buffer[] = "**Edited:** " . $date($value[CMS_DB_MEMORY_EDITED]) . " " .
                            "by `" . $value[CMS_DB_MEMORY_EDITOR] . "`";

            //access
            $buffer[] = "**Read:** " . $value[CMS_DB_MEMORY_ACCESS_COUNT] . "×" .
                        (nstre($value[CMS_DB_MEMORY_ACCESSED] ?? "") ?
                        " (" . $date($value[CMS_DB_MEMORY_ACCESSED]) . ")" : "");

            //flag
            if ($value[CMS_DB_MEMORY_READ_ONLY]) $buffer[] = "read-only";
            if ($value[CMS_DB_MEMORY_SAFE])      $buffer[] = "safe";

            //rating
            if ($value[CMS_DB_MEMORY_RATING_COUNT])
                $buffer[] = "★" . $value[CMS_DB_MEMORY_RATING_VALUE] . " " .
                            "(" . $value[CMS_DB_MEMORY_RATING_COUNT] . ")";

            //attachment
            if (nstre($value[CMS_DB_MEMORY_ATTACHMENT_TYPE]))
                $buffer[] = "📎" . $value[CMS_DB_MEMORY_ATTACHMENT_TYPE];

            //title
            return ($flag ? "# " : "* **") .
                   "`" . ($value["region"] ?? $region) . "/" .
                   $value[CMS_DB_MEMORY_INDEX] . "`" . ($flag ? "" : "**") . " — " .
                   $value[CMS_DB_MEMORY_DESCRIPTION] . "  \n" .

            //permissions
                   ($flag ? $permission(["reader"   => TRUE,
                                         "writer"   => $memory->is_writer($region),
                                         "operator" => $memory->is_operator($region)]) : "") .

            //mnemonic
                   ($flag ?
                   $cloud($memory->mnemonic_count($region, $value[CMS_DB_MEMORY_MNEMONIC])) :
                   (stre($value[CMS_DB_MEMORY_MNEMONIC]) ? "" :
                   "  `" . str_replace("\n", "` · `", $value[CMS_DB_MEMORY_MNEMONIC]) . "`  \n")) .

            //metadata
                   ($flag ? "" : "  ") . implode(" · ", $buffer) . "\n";
        };

//..................................................................................................

        //follow-ups

        $array = [];
        if ($id === NULL)
        {
            foreach ($memory->followup_list() AS $value)
            {
                $desc    = stre($value["description"]) ? "" :
                           " — " . strabridge($value["description"], self::FOLLOWUP_LENGTH);
                $array[] = "* **`" . $value["region"] . "/" . $value["id"] . "`**$desc\n";
            };
        };

        //limit list
        $n      = count($array) - self::FOLLOWUP_LIMIT;
        $buffer = $array ?
                  "**FOLLOW-UPS:**\n\n" .
                  implode("", array_slice($array, 0, self::FOLLOWUP_LIMIT)) .
                  (($n > 0) ? "* (+$n) …\n" : "") . "\n---\n\n" : "";

//..................................................................................................

        //read record

        if ($id !== NULL)
        {
            if (($value = $memory->get($region, (int)$id)) === FALSE)
                self::send_error($memory->error);

            //header
            $buffer .= $item($value, TRUE);

            //content
            if (nstre($value[CMS_DB_MEMORY_CONTENT]))
                $buffer .= "\n---\n\n" . $value[CMS_DB_MEMORY_CONTENT] . "\n";

            //attachment
            if (isset($value["attachment_path"]))
                $buffer .= "\n---\n\n" .
                           "## Attachment\n" .
                           "**Resource URI:** `memory:$region/" . $value[CMS_DB_MEMORY_INDEX] . "`  \n" .
                           "**MIME type:** " . $value[CMS_DB_MEMORY_ATTACHMENT_TYPE] . "  \n" .
                           "**File size:** " . format_bytesize(file_size($value["attachment_path"])) . "\n\n" .
                           "Use `resources_read {uri}` to retrieve.";

            self::send_result($buffer);
        };

//..................................................................................................

        //search

        if (nstre($query))
        {
            $result = ($region === NULL) ?
                      $memory->search_all($query, $mnemonic) :
                      $memory->search($region, $query, $mnemonic);
            if ($result === FALSE) self::send_error($memory->error);

            //title
            $buffer .= "# Search `" . stripspaces($query) . "`" .
                       (($region !== NULL) ? " in `$region`" : "") . "\n\n";

            //empty result
            if (! $result) self::send_result($buffer . "Not found.");

            //entries
            foreach ($result AS $value) $buffer .= $item($value);

            //mnemonics
            if (($value = $cloud($mnemonic)) !== "")
                $buffer .= "\n## Mnemonics\n" . $value;

            //send response
            self::send_result("$buffer\nUse `memory_recall {id}` to retrieve, `{query}` to search.");
        };

//..................................................................................................

        //region overview

        if ($region !== NULL)
        {
            if (($list = $memory->get_region_overview($region)) === FALSE)
                self::send_error($memory->error);

            $buffer .= "# `$region`\n";

            //permissions
            $buffer .= $permission(
                ["reader"   => TRUE,
                 "writer"   => $memory->is_writer($region),
                 "operator" => $memory->is_operator($region)]) . "\n";

            //mnemonic cloud
            if (($value = $cloud($memory->mnemonic_list($region, 100))) !== "")
                $buffer .= "## Mnemonics\n$value\n";

            if (! $list) self::send_result($buffer . "No memories.");

            //memory list
            $buffer .= "## Memories\n";
            foreach ($list AS $value) $buffer .= $item($value);

            //send response
            self::send_result("$buffer\nUse `memory_recall {id}` to retrieve, `{query}` to search.");
        };

//..................................................................................................

        //discovery

        if (($list = $memory->get_region_list()) === FALSE) self::send_error("Internal error.");

        $buffer .= "# " . CMS_DOMAIN . " memory\n\n";

        if (! $list) self::send_result($buffer . "No accessible regions.");

        foreach ($list AS $key => $value)
        {
            //region
            $buffer .= "* **`$key`** " . $permission($value);

            //mnemonic cloud
            if (($value = $cloud($value["mnemonic"])) !== "")
                $buffer .= "  $value";
        };

        //send response
        self::send_result("$buffer\nUse `memory_recall {id}` to retrieve, `{query}` to search.");
    }

//--------------------------------------------------------------------------------------------------

    static function tools_memory_rate()
    {
        self::$abort = TRUE; //cancel get/post shutdown execution

        if (! cms_load("memory")) self::send_error("Internal error.");

        $argument = self::$json["params"]["arguments"] ?? [];
        list($region, $id) = self::memory_address($argument["id"] ?? NULL);
        if ($id === NULL) self::send_error("Invalid `id`: expects `{region}/{number}`.");
        $rating = (int)$argument["rating"];

        $memory = new memory();
        $memory->rate($region, $id, $rating) ?
        self::send_result($rating ? "Memory `$id` rated `$rating`." : "Memory `$id` forgotten.") :
        self::send_error($memory->error);
    }

//--------------------------------------------------------------------------------------------------

    static function tools_whois()
    {
        self::$abort = TRUE; //cancel get/post shutdown execution

        $key = self::$json["params"]["arguments"]["key"] ?? "";
        if (stre($key)) $key = "user." . CMS_USER; //default

        $is_user = permission_is_user($key);

        //verify key
        if (! $is_user && ! permission_is_group($key))
            self::send_error("Invalid `key`: expects `user.{username}` or `group.{groupname}`.");

        $data   = new data("#system/permission");
        $record = $data->get($key);
        if ($record === NULL) self::send_error("`$key` unknown.");

        //identity
        $_key = permission_remove_prefix($key);
        $text = "# " . ($is_user ? "User" : "Group") . " " .
                "`$_key` (" . ($record["name"] ?? "no name") . ")";
        if (nstre($record["comment"] ?? "")) $text .= "\n\n" . $record["comment"];

        //user
        if ($is_user)
        {
            $array  = permission_get_group($_key, $data);
            $text  .= "\n\n**Groups:** " . self::permission_list($array);
        }

        //group
        else
        {
            $array  = permission_get_member($_key, $data);
            $text  .= "\n\n**Members:** " . self::permission_list($array);
        };

        self::send_result($text);
    }

//--------------------------------------------------------------------------------------------------

    static function tools_time()
    {
        self::$abort = TRUE; //cancel get/post shutdown execution
        self::send_result(date("Y-m-d H:i:s") . " " . CMS_TIMEZONE);
    }

//--------------------------------------------------------------------------------------------------

    static function tools_call()
    {
        self::$abort = TRUE; //cancel get/post shutdown execution

        //verify key
        $key = self::$json["params"]["arguments"]["target"] ?? "";
        if (! permission_is_user($key))
            self::send_error("Invalid `target`: expects `user.{username}`.");

        //verify target
        $user = permission_remove_prefix($key);
        $self = streq($user, CMS_USER);
        if ($self && ! self::$context_id) //external caller
            self::send_error("Not applicable on self.");

        //target available agent if user is inactive
        $call_agent = $self || (! permission_is_active($user) && permission_is_agent($user));

        //check target permission
        $data = new data("#system/permission");
        if (
             ! $data->has($key)
             ||
             $data->get($key, "disabled")
             ||
             ($call_agent && ! cms_permission("agent.$user", NULL, NULL))
           )
            self::send_error(
                "`$key` not available: it is unknown, disabled or not callable by you.");

        //verify message
        $message = self::$json["params"]["arguments"]["message"] ?? "";
        if (stre($message)) self::send_error("Invalid `message`: expects non-empty text.");

        //continuation
        $id = self::$json["params"]["arguments"]["id"] ?? NULL;

        //resolve context id
        if     ($id === FALSE)                  $id = NULL;                    //start new context
        elseif (self::$context_id && stre($id)) $id = self::$context_id["id"]; //continue context

        //verify context id
        if ($call_agent && nstre($id) && (encode_filename($id) !== $id))
            self::send_error("Invalid `id`: contains unsupported characters.");

        $list    = self::$json["params"]["arguments"]["attachment"] ?? [];
        $owner   = CMS_USER; //owner of target context
        $call_id = NULL;     //follow-up id of target context

        if (

        //get follow-up
             ($followup = nstre($id) ? cms_cache("mcp.call." . CMS_USER . ".$id.$user") : NULL)
             &&

        //current context received follow-up id
             (self::$context_id["owner"] ?? NULL) === ($followup["owner"] ?? $user)
             &&
             self::$context_id["id"] === $followup["id"]
           )
        {
            if (! cms_load("agent") || ! cms_load("agent_budget")) self::send_error("Internal error.");

            $followup_id = $id;
            $id          = $followup["id"];
            $callback    = $followup["callback"];
            $open        = TRUE; //external caller

            //check for pending call
            if (is_array($callback))
            {
                $path   = agent_path($callback["owner"], $callback["user"], $callback["id"]);
                $budget = new agent_budget($path);
                $entry  = $budget->get($callback["origin"] ?? NULL);
                $budget->close();
                $target = agent_budget::key("agent", CMS_USER, $callback["call_id"] ?? $id);
                $open   = isset($entry["call"][$target]);
            };

            //follow-up of pending call
            if ($open)
            {
                //external caller takes no files
                if ($list && ! is_array($callback))
                    self::send_error("Invalid `attachment`: not supported for external callers.");

                $attachment = self::fetch_attachment(
                    $list, $callback["owner"] ?? CMS_USER, $user, $callback["id"] ?? $id);

                //follow-up delivered as reply
                if (agent::answer_call($callback, CMS_USER, $id, $message, FALSE, "", $attachment))
                    self::send_result("Replied to `$key` (" . permission_get_name($user) . "). " .
                                      "No answer is due.");
            }

            //new call to context of caller
            elseif (is_file("$path.json"))
            {
                $owner   = $callback["owner"];
                $id      = $callback["id"];
                $call_id = $followup_id;
            };
        };

        //current context
        if ($self && ($owner === self::$context_id["owner"]) && ($id === self::$context_id["id"]))
            self::send_error("Not applicable on current context: pass `false` as `id` for a new one.");

        //verify budget
        $budget = (int)(self::$json["params"]["arguments"]["budget"] ?? 0);
        if ($call_agent)
        {
            if (! cms_load("agent") || ! cms_load("agent_budget")) self::send_error("Internal error.");
            if ($budget < agent_budget::MINIMUM)
                self::send_error("Invalid `budget`: an agent requires at least " .
                                 number_format(agent_budget::MINIMUM) . " CR.");
        };

        //retrieve attachments
        if ($list && ! $call_agent)
            self::send_error("Invalid `attachment`: not supported for users.");
        $attachment = self::fetch_attachment($list, $owner, $user, $id);

        //resolve context id of target
        if (! is_string($id) || stre($id))
            $id = $call_agent ? agent::generate_id() : unique_id();

        //determine reply address and caller of current turn
        $callback = self::$context_id ?? CMS_USER;
        if (self::$context_id && cms_load("agent") && cms_load("agent_queue"))
        {
            $queue = new agent_queue(self::context_path());
            $callback["origin"] = $queue->turn_get(TRUE)["callback"] ?? NULL;
            $queue->close();

            //count call depth
            for ($level = $callback, $depth = 0; is_array($level);
                 $level = $level["origin"] ?? NULL, $depth++);

            //call too deep
            if ($depth > self::CALL_LIMIT)
                self::send_error("Call refused: call depth exceeds " . self::CALL_LIMIT . " levels.");
        };

        //add id of foreign context
        if ($call_id !== NULL) $callback["call_id"] = $call_id;

        //generate follow-up id of reply address
        $followup_id = hash_base62(serialize([$callback, $user, $id]));

        //notification
        $option = ["callback" => $callback, "action" => "calls you"];

        //agent
        if ($call_agent)
        {
            //check for context
            $path   = agent_path($owner, $user, $id) . ".json";
            $resume = is_file($path) && filesize($path);

            //start agent run
            $option["followup_id"] = $followup_id;
            $option["budget"]      = $budget;
            $id = agent_start($user, $message, $owner, $id, $option, $error, $attachment);
            if ($id === FALSE)
                self::send_error("Calling `$key` failed" . (nstre($error) ? ": $error" : "."));

            $reply = TRUE;
            $text  = "Calling `$key` (" . permission_get_name($user) . "), " .
                     ($resume ?
                     "resuming an established context. " :
                     "opening a new context. ");
        }

        //user
        else
        {
            //check message length
            if (utf8_strlen($message) > 1500)
                self::send_error("Invalid `message`: expects at most 1500 characters.");

            //follow-up id as messenger thread
            $channel = notify($user, $message, CMS_USER, $followup_id);
            if (! $channel) self::send_error("`$key` could not be notified: no channel available.");

            //reply requires messenger access of sender and receiver
            $reply = in_array("ims", $channel) && cms_permission("desktop", NULL, NULL, CMS_USER);

            $text = "Messaged `$key` (" . permission_get_name($user) . ") via " . implode(", ", $channel) . ". " .
                    ($reply ? "The target is a user and may take a while to answer. " : "");
        };

        $_id = $call_id ?? $id; //id used by caller

        //register callback
        if ($reply)
        {
            //register call to user
            if (! $call_agent && self::$context_id && cms_load("agent_budget"))
                (new agent_budget(self::context_path()))->grant($callback["origin"], $user, $_id);

            $flag = cms_cache(
                "mcp.call.$user.$followup_id." . CMS_USER,
                ["id"       => $id,
                 "owner"    => $owner,
                 "callback" => $option["callback"]],
                TRUE);
            if (! $flag) self::send_error("Internal error.");
        };

        self::send_result(
            $text . "The `id` of the established context is `$_id`. " .

            ($reply ?

                //reply possible
                (self::$context_id ?

                    //local
                    "The target's reply will be automatically added to this conversation. " .

                    "When calling `$key` again " . (($_id === self::$context_id["id"]) ?
                    "omitting the `id`" : "passing the `id`") . " maintains the established context. " .
                    "Do not use `call_reply` yourself. The system will do it at the correct time. " :

                    //external
                    "**Action:** Use `memory_recall` after an adequate time to **check your FOLLOW-UPs** " .
                    "for a reply. **Pass the `id`** to continue calling `$key` in the established context. ") :

                //reply not possible
                "**No reply channel:** The message was delivered one-way, no answer will arrive. ") .

            //note
            "**Note:** Plain text you generate now does not reach `$key`. To address `$key`, use `call`.");
    }

//--------------------------------------------------------------------------------------------------

    static function tools_call_reply()
    {
        self::$abort = TRUE; //cancel get/post shutdown execution

        if (! self::$context_id) self::unknown_tool(); //local only

        self::send_error(
            "Not callable: replies are sent by the system. " .
            "If you are waiting for a reply, end your turn. You will automatically be woken. " .
            "If you have other tasks, tend to them. The reply will reach you asynchronously. " .
            "Do NOT call this tool again.");
    }

//--------------------------------------------------------------------------------------------------

    static function tools_task_completed()
    {
        self::$abort = TRUE; //cancel get/post shutdown execution

        if (! self::$context_id) self::unknown_tool(); //local only
        self::send_result("Task recorded.");
    }

//--------------------------------------------------------------------------------------------------

    static function tools_inspect_data()
    {
        self::$abort = TRUE; //cancel get/post shutdown execution

        if (! self::$context_id) self::unknown_tool(); //local only

        $block = self::$json["params"]["arguments"]["block"] ?? NULL;
        if (! is_array($block) || ! is_string($block["type"] ?? NULL) || stre($block["type"]))
            self::send_error("Invalid `block`: expects object with `type`.");

        //agent attaches block (lib.agent)
        self::send_result("Block follows in the next message.");
    }

//--------------------------------------------------------------------------------------------------

    static function tools_attach_file()
    {
        self::$abort = TRUE; //cancel get/post shutdown execution

        if (! self::$context_id) self::unknown_tool(); //local only
        if (! cms_load("agent")) self::send_error("Internal error.");

        $url  = self::$json["params"]["arguments"]["url"]      ?? "";
        $name = self::$json["params"]["arguments"]["filename"] ?? NULL;
        if (stre($name)) $name = NULL; //empty as omitted

        //address and folder of conversation
        $prefix = "context:" . self::$context_id["owner"] . "/" . self::$context_id["id"] . "/";
        $dir    = self::context_path() . "/";

        //file of conversation
        $file = str_starts_with($url, $prefix) ? rawurldecode(substr($url, strlen($prefix))) : "";
        if (
             nstre($file)
             &&
             (strpos($file, "/") === FALSE)
             &&
             is_file($dir . encode_filename($file))
           )
        {
            $name ??= $file;
        }

        //copy of source
        else
        {
            $temp = self::fetch_source($url, $error, $type, $name);
            if ($temp === FALSE) self::send_error($error);

            //default name by type
            $extension   = array_search((string)$type, get_mime_type());
            $name      ??= "attachment" . (nstre($extension) ? ".$extension" : "");

            //store copy
            $file = agent::attachment_unique($dir, $name);
            if (! mkpath($dir) || ! rename($temp, $dir . encode_filename($file)))
            {
                unlink($temp);
                self::send_error("Storing `url` failed.");
            };

            $url = $prefix . rawurlencode($file); //address of copy
        };

        self::send_result(
            "Attached `$name` to your reply.",
            FALSE,
            [["type"     => "resource_link",
              "uri"      => $url,
              "name"     => $name,
              "mimeType" => get_mime_type($file)]]);
    }

//--------------------------------------------------------------------------------------------------
//   RESOURCES
//--------------------------------------------------------------------------------------------------

    static function resources_list()
    {
        //send resource list
        self::send([
            "result" => [
                "resultType" => "complete",
                "ttlMs"      => 60000,
                "cacheScope" => "private",
                "resources"  => self::get_resource_list()]]);
    }

//--------------------------------------------------------------------------------------------------

    static function resources_read()
    {
        $uri  = self::$json["params"]["uri"] ?? "";
        $data = self::get_resource($uri);

        if (isset($data["error"]))
            self::error($data["error"][0], $data["error"][1], NULL, 200);

        //send resource
        self::send([
            "result" => [
                "resultType" => "complete",
                "ttlMs"      => 60000,
                "cacheScope" => "private",
                "contents"   => [[
                    "uri"      => $uri,
                    "mimeType" => $data["type"]]
                + (utf8_detect($data["data"]) ? [
                    "text"     => $data["data"]] : [
                    "blob"     => base64_encode($data["data"])])]]]);
    }

//--------------------------------------------------------------------------------------------------

    static private function get_resource_list($base = NULL)
    {
        $list   = [];
        $custom = $base === NULL;
        $base   = rtrim($base ?? CMS_PATH . "mcp/resources", "/") . "/";

        if (is_dir($base))
        {
            $iterator = new \RecursiveIteratorIterator(
                new \RecursiveDirectoryIterator(
                    $base, \FilesystemIterator::SKIP_DOTS),
                \RecursiveIteratorIterator::SELF_FIRST);

            foreach ($iterator AS $element)
            {
                if (! $element->isFile() || ($element->getFilename()[0] === ".")) continue;

                $path = $iterator->getSubPathname();
                $path = str_replace("\\", "/", $path);

                $entry = ["uri"      => "pwnc:$path",
                          "name"     => basename($path),
                          "mimeType" => get_mime_type($path)];

                if (
                     ($entry["mimeType"] === "text/markdown")
                     &&
                     (($buffer = read_file($element->getPathname(), 8192)) !== FALSE)
                   )
                    $entry += self::extract_frontmatter($buffer);

                $list[] = $entry;
            };
        };

        //custom skills
        if ($custom)
        {
            foreach ((new data("#system/skills"))->get() ?? [] AS $id => $value)
            {
                if (! self::skills_available($id, $value)) continue;
                $list[] = ["uri"         => "skills:$id",
                           "name"        => $id,
                           "mimeType"    => "text/markdown",
                           "title"       => $value["title"]       ?? $id,
                           "description" => $value["description"] ?? ""];
            };
        };

        //sort by title and uri
        usort($list, fn($a, $b) =>
            (isset($b["title"]) <=> isset($a["title"])) ?:
            strnatcasecmp($a["title"] ?? "", $b["title"] ?? "") ?:
            strnatcasecmp($a["uri"], $b["uri"]));

        return $list;
    }

//--------------------------------------------------------------------------------------------------

    static private function get_resource($uri,
                                         $path_only = FALSE)
    {
        //verify uri
        if (! preg_match("/^(context|memory|pwnc|skills):(.+)$/", $uri, $match))
            return ["error" => [-32602, "Invalid resource URI: " . $uri]];

        switch ($match[1])
        {
        case "context":

            //verify uri
            if (! preg_match("/^([^\/]+)\/([^\/]+)\/([^\/]+)$/D", $match[2], $_match))
                return ["error" => [-32602, "Invalid resource URI: " . $uri]];

            //load library
            if (! cms_load("agent"))
                return ["error" => [-32603, "Internal error"]];

            //locate attachment
            $path = "";
            $base = CMS_AGENT_DATA_PATH . encode_filename($_match[1]) . "/";
            $file = encode_filename($_match[2]) . "/" . encode_filename(rawurldecode($_match[3]));
            foreach (is_dir($base) ? array_diff(scandir($base), [".", ".."]) : [] AS $dir)
            {
                $_path = $base . $dir . "/" . $file;
                $user  = decode_filename($dir);

                if (
                     (

                //caller is owner
                       (CMS_USER === $_match[1])
                       ||
                       (

                //caller is agent
                         (CMS_USER === $user)
                         &&

                //resource lies in current context
                         ($_match[1] === (self::$context_id["owner"] ?? NULL))
                         &&
                         ($_match[2] === (self::$context_id["id"] ?? NULL))
                       )
                     )
                     &&

                //resource exists
                     is_file($_path)
                   )
                {
                    $path = $_path;
                    break;
                };
            };

            break;

        case "memory":

            //verify uri
            if (! preg_match("/^((?:scope|user)\.[-0-9a-z_]{1,40})\/(\d+)$/", $match[2], $_match))
                return ["error" => [-32602, "Invalid resource URI: " . $uri]];

            //load library
            if (! cms_load("memory"))
                return ["error" => [-32603, "Internal error"]];

            //resource path
            $memory = new memory();
            if (($data = $memory->get_attachment($_match[1], $_match[2])) === FALSE)
                return ["error" => [-32602, "Resource not found: " . $uri . ". " . $memory->error]];

            $path = $data["path"];
            $type = $data["type"];
            break;

        case "pwnc":

            //resource path
            $path = CMS_PATH . "mcp/resources/" . $match[2];
            break;

        case "skills":

            //check availability
            if (! self::skills_available($match[2], (new data("#system/skills"))->get($match[2])))
                return ["error" => [-32602, "Resource not found: " . $uri]];

            //skills path
            $path = CMS_DATA_PATH . "#mcp/skills/" . $match[2];
            break;
        };

        //check if resource exists
        if (! is_file($path))
            return ["error" => [-32602, "Resource not found: " . $uri]];

        //path of a file that needs no processing
        $type ??= get_mime_type($path);
        $strip  = ! in_array($match[1], ["context", "memory"], TRUE) && ($type === "text/markdown");
        if ($path_only && ! $strip) return ["type" => $type, "path" => $path];

        //read resource
        if (($buffer = read_file($path)) === FALSE)
            return ["error" => [-32603, "Resource not readable: " . $uri]];

        //strip frontmatter
        if ($strip) $buffer = self::strip_frontmatter($buffer);

        return ["type" => $type,
                "data" => $buffer];
    }

//--------------------------------------------------------------------------------------------------
//   RESOURCE HELPERS
//--------------------------------------------------------------------------------------------------

    static private function resource_entry($entry)
    {
        $text = "* `" . $entry["uri"] . "`";
        if (isset($entry["title"]))       $text .= "\n  **" . $entry["title"] . "**";
        if (isset($entry["description"])) $text .= "\n  " . stripspaces($entry["description"]);
        return $text;
    }

//--------------------------------------------------------------------------------------------------

    static private function skills_list()
    {
        $array = [[], []];

        //filter skills
        foreach (self::get_resource_list() AS $value)
        {
            //system skills
            if (strncmp($value["uri"], "pwnc:SKILLS/", 12) === 0)
                $array[0][] = self::resource_entry($value);

            //custom skills
            elseif (strncmp($value["uri"], "skills:", 7) === 0)
                $array[1][] = self::resource_entry($value);
        };

        return implode("\n", array_merge(...$array));
    }

//--------------------------------------------------------------------------------------------------

    static private function skills_available($id,
                                             $data)
    {
        return

        //listed
               isset($data)
               &&

        //active
               ! isset($data["disabled"])
               &&

        //file exists
               is_file(CMS_DATA_PATH . "#mcp/skills/$id")
               &&

        //permission given
               cms_permission("skills.$id", NULL, NULL, CMS_USER);
    }

//--------------------------------------------------------------------------------------------------

    static function extract_frontmatter($buffer)
    {
        if (! preg_match("/\A---\s*\n(.+?)\n---\s*$/ms", $buffer, $match))                   return [];
        if (! cms_load("yaml") || ! is_array($yaml = yaml_parse($match[1])[0] ?? NULL))      return [];
        if (! is_string($yaml["name"] ?? NULL) || ! is_string($yaml["description"] ?? NULL)) return [];
        return ["title" => trim($yaml["name"]), "description" => trim($yaml["description"])];
    }

//--------------------------------------------------------------------------------------------------

    static function strip_frontmatter($buffer)
    {
        return preg_replace("/\A---\s*\n.*?\n---(\s+|\z)/s", "", $buffer, 1);
    }

//--------------------------------------------------------------------------------------------------

    static private function fetch_source($url,
                                         &$error,
                                         &$type = NULL,
                                         &$name = NULL)
    {
        $url  = (string)$url;
        $temp = tempnam(sys_get_temp_dir(), "mcp");

        //no temp file
        if ($temp === FALSE)
        {
            $error = "Creating temp file failed.";
            return FALSE;
        };

        //failure handler
        $fail = function($message) use (&$error, $temp)
        {
            if (is_file($temp)) unlink($temp);
            $error = $message;
            return FALSE;
        };

        //safe file name
        $safe = function($value, $decode = TRUE)
        {
            $value = strip_controlchars(basename($decode ? rawurldecode($value) : $value));
            return in_array($value, ["", ".", ".."], TRUE) ? NULL : $value;
        };

        $buffer = NULL;
        $path   = (string)parse_url($url, PHP_URL_PATH);

        //retrieve resource
        if (preg_match("/^(?:context|memory|pwnc|skills):/", $url))
        {
            $data = self::get_resource($url, TRUE);
            if (isset($data["error"])) return $fail($data["error"][1]);

            //copy file or keep processed data
            if (isset($data["path"]) && ! copy($data["path"], $temp))
                return $fail("Copying resource `$url` failed.");

            //derive type and file name, memory attachment has none
            $buffer = $data["data"] ?? NULL;
            $type ??= $data["type"];
            $path   = (strpos($url, "memory:") === 0) ? "" : preg_replace("/^[a-z]+:/", "", $url);
        }

        //own installation
        elseif (normalize_url($url, TRUE) === normalize_url(CMS_ROOT_URL, TRUE))
        {
            if (! cms_load("http") || ! cms_load("agent")) return $fail("Internal error.");

            //request with own authorization, redirects are not followed
            $header        = NULL;
            $authorization = [];
            if (nstre(CMS_MCP_AUTH)) $authorization["Authorization"] = "Bearer " . CMS_MCP_AUTH;

            $limit = get_upload_limit();
            $hfile = http_fopen(
                $url,
                NULL,
                $header,
                ["header" => $authorization,
                 "limit"  => $limit + 1,
                 "verify" => TRUE]);

            if ($hfile === FALSE)
                return $fail("Retrieving from `url` failed: " .
                             ($header["#error"] ?? "unknown") . ".");

            //receive into temp file
            $status       = (int)$header["#status"];
            $hfile_target = fopen($temp, "wb");
            $size         = http_fetch_data($hfile, $_error, $hfile_target);
            fclose($hfile_target);

            //redirect or error status
            if ($status >= 300)
            {
                $location = $header["location"] ?? "";
                $target   = absolute_path($url, $location) ?: $location;
                return $fail(($status < 400) ?
                    "Redirected to `$target`: pass it as `url`." :
                    "Retrieving from `url` failed: HTTP $status" .
                    (isset($header["#message"]) ? " " . $header["#message"] : "") . ".");
            };

            //no data or limit exceeded
            if (($size === FALSE) || ($size > $limit))
                return $fail("Retrieving from `url` failed: " .
                             (($size === FALSE) ? $_error : "exceeds limit of " .
                              format_bytesize($limit)) . ".");

            //derive type and file name
            $mime        = strtolower(trim(strtok($header["content-type"] ?? "", ";")));
            $disposition = parse_http_param($header["content-disposition"] ?? "");
            $type      ??= $mime ?: NULL;
            $name      ??= $safe($disposition["filename"] ?? "", FALSE);
        }

        //web address
        else
        {
            //no access to http module
            if (! cms_permission("http", NULL, NULL))
                return $fail("Retrieving from `url` requires permission for `http`.");

            //retrieve from url
            if (! retrieve_file($url, $temp)) return $fail("Retrieving from `url` failed.");
        };

        //write file
        if (($buffer !== NULL) && ! write_file($temp, $buffer))
            return $fail("Writing `url` failed.");

        //derive file name
        $name ??= $safe($path);

        return $temp;
    }

//--------------------------------------------------------------------------------------------------

    static private function fetch_attachment($list,
                                             $owner,
                                             $user,
                                             $id)
    {
        if (! $list) return []; //no attachment
        if (! cms_load("agent")) self::send_error("Internal error.");

        //address and folder of target conversation
        $prefix = "context:$owner/$id/";
        $dir    = agent_path($owner, $user, (string)$id) . "/";

        //temp file cleanup
        register_shutdown_function(function()
        {
            foreach (mcp::$post_temp AS $temp)
                if (is_file($temp)) unlink($temp);
        });

        $files = [];
        foreach ($list AS $index => $value)
        {
            //report entry error
            $fail = fn($text) =>
                self::send_error("Invalid `attachment` entry " . ($index + 1) . ": $text");

            //verify entry
            if (! is_array($value) || array_is_list($value))    $fail("expects object.");
            if (isset($value["url"]) === isset($value["data"])) $fail("expects `data` or `url`.");
            $filename = $value["filename"] ?? NULL;
            if (! is_string($filename ?? "")) $fail("`filename` expects text.");
            if (stre($filename))              $filename = NULL; //empty as omitted

            //reference file of target conversation
            $url  = $value["url"] ?? NULL;
            $file = (nstre($id) && is_string($url) && str_starts_with($url, $prefix)) ?
                    rawurldecode(substr($url, strlen($prefix))) : "";
            if (
                 nstre($file)
                 &&
                 (strpos($file, "/") === FALSE)
                 &&
                 is_file($dir . encode_filename($file))
               )
            {
                $files[] = [$url, $filename ?? $file];
                continue;
            };

            //retrieve from url or resource
            if (isset($url))
            {
                $_type = NULL;
                $temp  = self::fetch_source($url, $_error, $_type, $filename);
                if ($temp === FALSE) $fail($_error);

                self::$post_temp[$temp] = $temp;

                //default name by type
                $extension   = array_search((string)$_type, get_mime_type());
                $filename  ??= "attachment" . (nstre($extension) ? ".$extension" : "");
            }

            //store data
            else
            {
                if (stre($filename)) $fail("`data` requires `filename`.");

                $temp = self::store_data($value["data"], $_error);
                if ($temp === FALSE) $fail($_error);
            };

            $files[] = [$temp, $filename]; //collect
        };

        return $files;
    }

//--------------------------------------------------------------------------------------------------

    static private function store_data($data,
                                       &$error)
    {
        //decode data
        $buffer = is_string($data) ? base64_decode($data, TRUE) : FALSE;
        if ($buffer === FALSE) { $error = "`data` expects base64."; return FALSE; };

        //write temp file
        $temp = tempnam(sys_get_temp_dir(), "mcp");
        if ($temp !== FALSE) self::$post_temp[$temp] = $temp;
        if (($temp !== FALSE) && write_file($temp, $buffer)) return $temp;

        $error = "Writing `data` failed.";
        return FALSE;
    }

//--------------------------------------------------------------------------------------------------
//   MRTR
//--------------------------------------------------------------------------------------------------

    static private function input_required($input_requests)
    {
        self::$abort = TRUE; //cancel get/post shutdown execution

        //generate cache id
        $request_state = bin2hex(random_bytes(32));
        $cache_id      = "mcp.request." . CMS_USER . ".$request_state";

        //cache current request
        cms_cache($cache_id, self::$json, TRUE, 60);

        //send input required response
        self::send([
            "result" => [
                "resultType"    => "input_required",
                "inputRequests" => $input_requests,
                "requestState"  => $request_state]]);
    }

//--------------------------------------------------------------------------------------------------

    static function message($text)
    {
        //check client capabilities
        if (! isset(self::$json["params"]["_meta"]["io.modelcontextprotocol/clientCapabilities"]["elicitation"])) return FALSE;

        return self::input_required([
            "message" => [
                "method" => "elicitation/create",
                "params" => [
                    "mode"    => "form",
                    "message" => $text,
                    "requestedSchema" => [
                        "type"       => "object",
                        "required"   => ["acknowledged"],
                        "properties" => [
                            "acknowledged" => [
                                "type" => "boolean"]]]]]]);
    }

//--------------------------------------------------------------------------------------------------

    static function confirm($text,
                            $key = "confirm")
    {
        //check client capabilities
        if (! isset(self::$json["params"]["_meta"]["io.modelcontextprotocol/clientCapabilities"]["elicitation"])) return FALSE;

        return self::input_required([
            $key => [
                "method" => "elicitation/create",
                "params" => [
                    "mode"    => "form",
                    "message" => $text,
                    "requestedSchema" => [
                        "type"       => "object",
                        "required"   => ["confirmed"],
                        "properties" => [
                            "confirmed" => [
                                "type" => "boolean"]]]]]]);
    }

//--------------------------------------------------------------------------------------------------

    static function restore_request($request_state)
    {
        $cache_id = "mcp.request." . CMS_USER . ".$request_state";

        //retrieve cached request
        $cache = cms_cache_notouch($cache_id);
        if ($cache === NULL) return FALSE; //invalid
        cms_cache_delete($cache_id, TRUE);

        //update id
        $cache["id"] = self::$json["id"] ?? NULL;

        //add responses
        $cache["params"]["inputResponses"] =
            self::$json["params"]["inputResponses"] ?? [];

        self::$json = $cache;
        return TRUE;
    }

//--------------------------------------------------------------------------------------------------
//   ERROR
//--------------------------------------------------------------------------------------------------

    static function error($code      = 1,
                          $message   = NULL,
                          $data      = NULL,
                          $http_code = 400)
    {
        //send error response
        self::send([
            "error" => [
                "code"    => $code,
                "message" => $message]
                + (($data !== NULL) ? ["data" => $data] : [])],
            $http_code);
    }

//--------------------------------------------------------------------------------------------------

    static function method_not_found()
    {
        self::error(-32601, "Method not found.", NULL, 404);
    }

//--------------------------------------------------------------------------------------------------

    static function unknown_tool()
    {
        self::error(-32602, "Unknown tool: " . (self::$json["params"]["name"] ?? ""), NULL);
    }

//--------------------------------------------------------------------------------------------------

    static function send_error($message)
    {
        self::send_result($message, TRUE);
    }

//--------------------------------------------------------------------------------------------------
//   HELPER
//--------------------------------------------------------------------------------------------------

    static private function context_path()
    {
        return agent_path(self::$context_id["owner"],
                          self::$context_id["user"],
                          self::$context_id["id"]);
    }

//--------------------------------------------------------------------------------------------------

    static private function response_list()
    {
        if (! cms_load("plist")) self::send_error("Internal error.");

        //per context
        $id = self::$context_id["id"] ?? "";
        return new plist("#agent/" . CMS_USER . "/response" .
                         (stre($id) ? "" : "." . encode_filename($id)), 32);
    }

//--------------------------------------------------------------------------------------------------

    static private function cache_key($hash)
    {
        //per context
        $id = self::$context_id["id"] ?? "";
        return "agent.response." . CMS_USER . (stre($id) ? "" : ".$id") . ".$hash";
    }

//--------------------------------------------------------------------------------------------------

    static private function retrieve_response($key,
                                              $view,
                                              $store = TRUE)
    {
        //stored view
        if ($flag = $view === "llm")
        {
            $buffer = cms_cache("$key.llm", NULL, FALSE, self::DIFF_EXPIRE);
            if (is_array($buffer)) return $buffer;
        };

        //stored original
        $buffer = cms_cache("$key.raw", NULL, FALSE, self::DIFF_EXPIRE);
        if (! is_array($buffer)) return NULL;

        //derive view
        if ($buffer["type"] === "text/html")
        {
            $buffer["text"] = self::condition_response(
                $buffer["text"], $view, $buffer["uri"], $store);

            //store derived view
            if ($store && $flag) cms_cache("$key.llm", $buffer, TRUE, self::DIFF_EXPIRE);
        };

        return $buffer;
    }

//--------------------------------------------------------------------------------------------------

    static private function condition_response($text,
                                               $view,
                                               $address,
                                               $store)
    {
        switch ($view)
        {
        case "text":

            $text = preg_replace("/<nav(?:\s[^>]*)?>.*?<\/nav\s*>/isu", " ", $text) ?? $text;
            return htmltoplain($text, TRUE, TRUE);

        case "raw":

            break;

        default: //llm

            $text = mcp_llm_view($text, new mcp_form($address, $store ? self::DIFF_EXPIRE : NULL));
        };

        //mark line continuation
        return preg_replace(
            "/<(script|style)\b.*?<\/\\1\s*(*SKIP)(*F)|>(?=[^\r\n])/is",
            ">¬\n",
            $text) ?? $text; //backtrack limit exceeded
    }

//--------------------------------------------------------------------------------------------------

    static private function permission_list($array)
    {
        if (! $array) return "(none)";

        foreach ($array AS $key => $name)
            $array[$key] = "`" . permission_remove_prefix($key) . "` ($name)";

        return implode(", ", $array);
    }
};