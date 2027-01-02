<?php /*

   PWNC Web Platform
   Copyright © 2026–present Patrick Heyer
   https://pwnc.it

   This software is subject to the included license.
   Please see /LICENSE.md for full details.

*/

namespace cms;

//==================================================================================================
//   INTERFACE
//==================================================================================================

$agent_process_object = function($_object) use (&$operator, &$object, &$owner, &$user, &$id)
{
    //extract object parts
    [$owner, $user, $id] = array_pad(preg_split("/\./", $_object, 3, PREG_SPLIT_NO_EMPTY), 3, "");

    //no owner selected
    if (stre($owner))
    {
        $owner = CMS_SUPERUSER; //default
    }

    //only operators can access other owners
    elseif (! $operator && nstreq($owner, CMS_SUPERUSER))
    {
        $owner = CMS_SUPERUSER;
        $user  = $id = "";
    }

    elseif (

    //user selected
             nstre($user)
             &&

    //not operator
             ! $operator
             &&

    //no permission to access user
             ! cms_permission("agent.$user", NULL, NULL)
           )
    {
        $user = $id = "";
    };

    //construct and store object in permanent cache
    $_object = $owner . (nstre($user) ? ".$user" . (nstre($id) ? ".$id" : "") : "");
    if ($_object === $object) return;

    $object = $_object;
    cms_cache("agent." . CMS_USER . ".object", $_object, TRUE);
};

//load library
if (! cms_load("agent")) ifc_inactive($ifc_page);

//check operator status
$operator = cms_permission("operator");

//upload limit
$upload_limit = get_upload_limit();

//retrieve selected object from permanent cache
cms_cache_init($object, "agent." . CMS_USER . ".object", CMS_SUPERUSER, TRUE);
$agent_process_object($object);

//accessible agent list
$agent_list = function()
{
    $array = [];
    $data  = new data("#system/permission");
    $data->move("first");

    while ($key = $data->move("next"))
    {
        if (! permission_is_user($key)) continue;

        $value = permission_remove_prefix($key);
        if (

        //not disabled
             ! $data->get($key, "disabled")
             &&

        //agent account
             permission_is_agent($value)
             &&

        //accessible
             cms_permission("agent.$value", NULL, NULL)
           )
            $array[$value] = permission_get_name($value, $value);
    };

    return $array;
};

//agent name
$agent_name = function($id) use (&$list_agent)
{
    return $list_agent[$id] ?? permission_get_name($id, $id);
};

//display task rating
$agent_rating = function($index) use (&$user, &$id, &$eval, $agent_name)
{
    if (! cms_load("agent_eval")) return "";

    $eval  ??= new agent_eval();
    $index   = (int)$index;
    $task    = $eval->get_task($user, $id, $index);
    if (! $task) return ""; //no task

    $buffer = "<div class=\"agent-rating\">" .
              "<div class=\"label\">" .
              x(sprintf(t("rating_question"), $agent_name($user))) .
              "</div>";

    $rating = (($task["status"] ?? "") === "completed") ? $task["rating"] : NULL;
    foreach (["good" => [1, t("rating_good")],
              "bad"  => [-1, t("rating_bad")]]
             AS $key => [$value, $label])
        $buffer .= "<button type=\"button\" " .
                           "title=\"" . x($label) . "\" " .
                           "onclick=\"agent_rate($index,$value,this.parentNode);\">" .
                   image("agent/icon_$key" . (streq($rating, $value) ? "_on" : "")) .
                   "</button>";

    return "$buffer</div>";
};

//==================================================================================================
//   MESSAGE HANDLING / SUB DISPLAY
//==================================================================================================

switch (CMS_IFC_MESSAGE)
{
case "mcp":
case "mcp_select":
case "mcp_add":
case "_mcp_add":
case "mcp_set":
case "mcp_del":
case "mcp_connect":
//..................................................................................................

    if (! $operator || ! cms_load("mcp_registry")) break;

    $registry = new mcp_registry();
    $data     = $registry->data;
    $connect  = FALSE;

    switch (CMS_IFC_MESSAGE)
    {
    case "mcp_select":
//..................................................................................................

        $mcp_object = $ifc_param;
        break;

    case "_mcp_add":
//..................................................................................................

        $name = trim(preg_replace("/[^-0-9A-Z_a-z]+/", "_", $name), "_");

        //no name or already used
        if (stre($name) || $data->has($name))
        {
            $ifc_response = t("err_server_name");
        }

        //no url or already used
        elseif (stre($url) || ($data->seek(["url" => $url]) !== FALSE))
        {
            $ifc_response = t("err_server_url");
        }

        //create
        else
        {
            $data->set($url, $name, "url");
            if ($data->save(NULL, TRUE))
            {
                $connect      = $registry->probe($name);
                $ifc_response = $connect ? t("msg_done") : t("msg_error");
                $mcp_object   = $name;
                break;
            };

            $ifc_response = t("msg_error");
        };

    case "mcp_add":
//..................................................................................................

        //init
        if (CMS_IFC_MESSAGE === "mcp_add") $name = $url = NULL;

        //display
        $ifc = new ifc(
            $ifc_response,
            $ifc_page,
            [t("command_confirm") . "|" . CMS_IFC_EDITION . "/command_confirm" => "javascript:ifc_post();",
             t("command_cancel") .  "|" . CMS_IFC_EDITION . "/command_cancel"  => "mcp"],
            ["mcp_object" => $mcp_object],
            "_mcp_add",
            t("command_add"));

        $ifc->set(t("name"),       "text 40 b", $name, NULL, "name");
        $ifc->set(t("server_url"), "text 40",   $url,  NULL, "url");

        $ifc->close();

    case "mcp_set":
//..................................................................................................

        if (blank($mcp_object) || ! $data->has($mcp_object)) break;

        //changed url
        $connect = nstreq($data->get($mcp_object, "url"), $url);

        //probe on changed url or failed probe
        $flag = $connect || (! $data->has($mcp_object, "auth_type") && $data->has($mcp_object, "error"));

        //delete token bound to previous url
        if ($connect) foreach (["token", "refresh_token", "expire"] AS $key) $data->del($mcp_object, $key);

        $data->set($url,             $mcp_object, "url");
        $data->set(isset($disabled), $mcp_object, "disabled");

        //auth type
        $auth = $data->get($mcp_object, "auth_type");

        //entered token without oauth
        if (in_array($auth, ["none", "token"], TRUE))
            $data->set($token, $mcp_object, "token");

        //entered client of unregistered oauth
        if (($auth === "oauth") && ! $data->has($mcp_object, "auto"))
        {
            $data->set($client_id,     $mcp_object, "client_id");
            $data->set($client_secret, $mcp_object, "client_secret");
        };

        //save and measure (probe measures implicitly)
        $flag = $data->save(NULL, TRUE) &&
                ($flag ? $registry->probe($mcp_object) : $registry->measure($mcp_object));

        $ifc_response = $flag ? t("msg_done") : t("msg_error");
        break;

    case "mcp_del":
//..................................................................................................

        if (blank($list)) break;

        foreach ($list AS $value) $data->del($value);

        $ifc_response = $data->save() ? t("msg_done") : t("msg_error");
        break;

    case "mcp_connect":
//..................................................................................................

        if (blank($mcp_object) || ! $data->has($mcp_object)) exit();

        //redirect to authorization server
        if (($url = $registry->connect($mcp_object)) !== FALSE)
        {
            header("Location: $url", TRUE, 302);
            exit();
        };

        exit(x($data->get($mcp_object, "error")));
    };

    //selected server
    if (blank($mcp_object) || ! $data->has($mcp_object)) $mcp_object = NULL;

    //permission
    if ($mcp_object !== NULL)
        ifc_permission(["mcp.$mcp_object" => t("mcp_server") . ": $mcp_object"]);

    //retrieve servers
    $array = $data->get() ?? [];
    ksort($array, SORT_NATURAL);

    //menu
    $menu = [t("command_add") . "|trigger/command_add" => "mcp_add"];
    if ($array) $menu[t("command_delete_selected") . "|agent/command_delete"] = "#mcp_del";
    $menu[t("command_close") . "|agent/command_cancel"] = NULL;

    //display
    $ifc = new ifc(
        $ifc_response,
        $ifc_page,
        $menu,
        ["mcp_object" => $mcp_object],
        NULL,
        t("mcp"));

    echo("<table class=\"layout\">" .

         "<colgroup>" .
         "<col>" .
         (($mcp_object !== NULL) ? "<col style=\"WIDTH:0\">" : "") .
         "</colgroup>" .

         "<tr>" .
         "<td>");

    //server list
    ifc_table_open("varied");
    echo("<colgroup>" .
         "<col style=\"WIDTH:0\">" .
         "<col span=\"3\">" .
         "</colgroup>" .

    //header
         "<tr>" .
         "<td class=\"select\">" .
         "</td>" .
         "<th>" .
         t("name") .
         "</th>" .
         "<th>" .
         t("status") .
         "</th>" .
         "<th>" .
         t("info") .
         "</th>" .
         "</tr>");

    foreach ($array AS $key => $value)
    {
        //state
        if (isset($value["disabled"]))  $state = "disabled";
        elseif (isset($value["error"])) $state = "error";
        else                            $state = $value["auth_type"] ?? "";

        //status
        $status = match ($state)
        {
            "disabled" => t("disabled"),
            "error"    => $value["error"],
            "none"     => t("mcp_ready"),
            "token"    => isset($value["token"]) ? t("mcp_ready")     : t("mcp_token_required"),
            "oauth"    => isset($value["token"]) ? t("mcp_connected") : t("mcp_not_connected"),
            default    => t("mcp_error")
        };

        //tool count and estimated tokens
        $info = blank($value["tool_count"]) ? "" :
                format_number($value["tool_count"]) . " " . t("tools") . " · ~" .
                format_number(intdiv((int)($value["tool_size"] ?? 0), 4)) . " " . t("tokens");

        $name = x($key);
        if ($flag = streq($mcp_object, $key)) $name = "<strong>$name</strong>";

        echo("<tr>" .

        //selection
             "<td class=\"select\">");
        $ifc->set(NULL, "checkbox", $key, $flag, "list[]");
        echo("</td>" .

        //name
             "<td>" .
             "<a href=\"javascript:ifc_post('mcp_select','" . qrx($key) . "');\">" .
             image("agent/icon_" . (in_array($state, ["disabled", "error"], TRUE) ? $state : "tool")) . " $name" .
             "</a>" .
             "</td>" .

        //status
             "<td class=\"br\">" .
             x($status) .
             "</td>" .

        //info
             "<td>" .
             x($info) .
             "</td>" .
             "</tr>");
    };

    ifc_table_close();

    echo("</td>");

    //server settings
    if ($mcp_object !== NULL)
    {
        $value = $data->get($mcp_object);
        $auth  = $value["auth_type"] ?? "";

        echo("<td>");
        ifc_table_open();

        //header
        echo("<tr>" .
             "<th>" .
             t("settings") .
             "</th>" .
             "</tr>" .

        //settings
             "<tr>" .
             "<td>");

        $ifc->set(t("server_url"), "text 40 w", $value["url"] ?? "", NULL, "url");

        //disabled
        echo("<div class=\"bar\">");
        $ifc->set(t("disabled"), "checkbox", TRUE, isset($value["disabled"]), "disabled");

        //connect button
        echo("<div>");
        if ($auth === "oauth")
        {
            $ifc->set(
                t("command_connect"),
                "button",
                "javascript:load_page('" .
                q(cms_url(["ifc_page"    => CMS_IFC_PAGE,
                           "ifc_message" => "mcp_connect",
                           "mcp_object"  => $mcp_object])) . "');");

            //connect after add or url change
            if ($connect) echo(jscript("document.currentScript.previousElementSibling.click();"));
        };

        //save button
        $ifc->set(t("command_save"), "button", "mcp_set");
        echo("</div>" .
             "</div>");

        //credentials
        if (! isset($value["auto"]))
        {
            switch ($auth)
            {
            case "none":
            case "token":

                $ifc->set(t("token"), "password 40 w", $value["token"] ?? "", NULL, "token");
                break;

            case "oauth":

                $ifc->set(t("client_id"),     "text 40 w",     $value["client_id"]     ?? "", NULL, "client_id");
                $ifc->set(t("client_secret"), "password 40 w", $value["client_secret"] ?? "", NULL, "client_secret");
            };
        };

        echo("</td>" .
             "</tr>");
        ifc_table_close();
        echo("</td>");
    };

    echo("</tr>" .
         "</table>");

    $ifc->close();

case "skills":
case "skills_display":
case "skills_select":
case "skills_add":
case "_skills_add":
case "skills_upload":
case "skills_set":
case "skills_del":
//..................................................................................................

    if (! $operator) break;

    $data = new data("#system/skills");
    $path = CMS_DATA_PATH . "#mcp/skills/";

    switch (CMS_IFC_MESSAGE)
    {
    case "skills_display":
//..................................................................................................

        //retrieve file
        $buffer = (! blank($skills_object) && $data->has($skills_object)) ?
                  read_file($path . $skills_object) : FALSE;
        if ($buffer === FALSE) exit();

        //markdown script
        ob_start();

?><script data-agent-info="ignore">

load_script("pwnc/javascript/marked.js", () =>
{
    marked.use({ walkTokens : (token) => { if (token.type === "code") token.escaped = true; },
                 renderer   : { codespan({text}) { return "<code>" + text + "</code>"; }}});

    const el = document.querySelector("DIV.text");
    el.innerHTML = marked.parse(el.innerHTML.replace(/<br[^>]*>/g, "\n"));
});

</script><?php

        //display
        preview("<div class=\"text br\">" .
                x(mcp::strip_frontmatter($buffer)) .
                "</div>" .
                ob_get_clean(),
                CMS_URL . "stylesheet/" . CMS_IFC_EDITION . ".css");
        exit();

    case "skills_select":
//..................................................................................................

        $skills_object = $ifc_param;
        break;

    case "_skills_add":
//..................................................................................................

        //name and file name
        $name = trim(strip_controlchars($name));
        $key  = str_replace(" ", "%20", encode_filename("$name.md"));

        //no name or already used
        if (stre($name) || $data->has($key))
        {
            $ifc_response = t("err_skills_name");
        }

        //create disabled skills
        else
        {
            $buffer = "---\n" .
                      "name: " . json_encode($name, JSON_UNESCAPED_SLASHES | JSON_UNESCAPED_UNICODE) . "\n" .
                      "description: \"\"\n" .
                      "---\n";

            if (write_file($path . $key, $buffer))
            {
                $data->set($name, $key, "title");
                $data->set(TRUE,  $key, "disabled");

                if ($data->save(NULL, TRUE))
                {
                    $skills_object = $key;
                    $ifc_response  = t("msg_done");
                    break;
                };
            };

            $ifc_response = t("msg_error");
        };

    case "skills_add":
//..................................................................................................

        //display
        $ifc = new ifc(
            $ifc_response,
            $ifc_page,
            [t("command_confirm") . "|" . CMS_IFC_EDITION . "/command_confirm" => "javascript:ifc_post();",
             t("command_cancel") .  "|" . CMS_IFC_EDITION . "/command_cancel"  => "skills"],
            ["skills_object" => $skills_object],
            "_skills_add",
            t("command_add_skills"));

        $ifc->set(t("name"), "text 40", $name ?? NULL, NULL, "name");

        $ifc->close();

    case "skills_upload":
//..................................................................................................

        //read file
        $buffer = (isset($ifc_file1_name) && is_file($ifc_file1) && is_uploaded_file($ifc_file1)) ?
                  read_file($ifc_file1) : FALSE;

        //front matter
        if (
             ($buffer !== FALSE)
             &&
             utf8_detect($buffer)
             &&
             ($frontmatter = mcp::extract_frontmatter($buffer))
           )
        {
            $title       = $frontmatter["title"];
            $description = $frontmatter["description"];

            //title and description required
            if (stre($title) || stre($description))
            {
                $ifc_response = t("err_skills_file");
                break;
            };

            //file name
            $key = str_replace(" ", "%20", encode_filename("$title.md"));

            //store
            if (mkpath($path) && move_uploaded_file($ifc_file1, $path . $key))
            {
                $data->set($title,       $key, "title");
                $data->set($description, $key, "description");

                if ($data->save(NULL, TRUE))
                {
                    $skills_object = $key;
                    $ifc_response  = t("msg_done");
                    break;
                };
            };

            $ifc_response = t("msg_error");
            break;
        };

        //invalid file
        $ifc_response = t("err_skills_file");
        break;

    case "skills_set":
//..................................................................................................

        if (blank($skills_object) || ! $data->has($skills_object)) break;

        //clean description
        $description = stripspaces(strip_controlchars($description));

        //front matter
        $frontmatter = mcp::extract_frontmatter(read_file($path . $skills_object));
        if (! $frontmatter) //unreadable file or invalid front matter
        {
            $ifc_response = t("err_skills_file");
            break;
        };

        //file with new description and content
        $buffer = "---\n" .
                  "name: "        . json_encode($frontmatter["title"], JSON_UNESCAPED_SLASHES | JSON_UNESCAPED_UNICODE) . "\n" .
                  "description: " . json_encode($description,          JSON_UNESCAPED_SLASHES | JSON_UNESCAPED_UNICODE) . "\n" .
                  "---\n\n" .
                  $content;

        //store
        if (write_file($path . $skills_object, $buffer))
        {
            $data->set($description,     $skills_object, "description");
            $data->set(isset($disabled), $skills_object, "disabled");

            if ($data->save(NULL, TRUE))
            {
                $ifc_response = t("msg_done");
                break;
            };
        };

        $ifc_response = t("msg_error");
        break;

    case "skills_del":
//..................................................................................................

        if (blank($list)) break;

        $error = FALSE;

        foreach ($list AS $value)
        {
            if (! $data->has($value)) continue; //not found
            if (is_file($path . $value) && ! unlink($path . $value)) { $error = TRUE; continue; };
            $data->del($value);
        };

        $ifc_response = ($data->save() && ! $error) ? t("msg_done") : t("msg_error");
        break;
    };

    //check selected skills
    if (blank($skills_object) || ! $data->has($skills_object)) $skills_object = NULL;

    //permission
    if ($skills_object !== NULL)
        ifc_permission(["skills.$skills_object" => t("skills") . ": " . $data->get($skills_object, "title")]);

    //retrieve skills
    $array = $data->get() ?? [];
    uasort($array, fn($a, $b) => strnatcasecmp($a["title"] ?? "", $b["title"] ?? ""));

    //menu
    $menu = [t("command_add_skills") . "|trigger/command_add" => "skills_add"];
    if ($array) $menu[t("command_delete_selected") . "|agent/command_delete"] = "#skills_del";
    $menu[t("command_close") . "|agent/command_cancel"] = NULL;

    //display
    $ifc = new ifc(
        $ifc_response,
        $ifc_page,
        $menu,
        ["skills_object" => $skills_object],
        NULL,
        t("skills"));

    //upload
    $ifc->set(t("skills_file"),    "file 30");
    $ifc->set(t("command_upload"), "button b", "skills_upload");
    echo(jscript("ifc_autopost(\"ifc_file1\", \"skills_upload\");", TRUE));

    //list and settings columns
    echo("<table class=\"layout\">" .

         "<colgroup>" .
         "<col>" .
         (($skills_object !== NULL) ? "<col style=\"WIDTH:0\">" : "") .
         "</colgroup>" .

         "<tr>" .
         "<td>");

    //skills list
    ifc_table_open("varied");
    echo("<colgroup>" .
         "<col style=\"WIDTH:0\">" .
         "<col style=\"WIDTH:0\">" .
         "<col>" .
         "</colgroup>" .

    //header
         "<tr>" .
         "<td class=\"select\">" .
         "</td>" .
         "<th>" .
         t("title") .
         "</th>" .
         "<th>" .
         t("description") .
         "</th>" .
         "</tr>");

    foreach ($array AS $key => $value)
    {
        $_key     = qrx($key);
        $disabled = $value["disabled"] ?? FALSE;
        $title    = x(strabridge($value["title"] ?? ""));
        if ($flag = streq($skills_object, $key)) $title = "<strong>$title</strong>";

        echo("<tr>" .

        //selection
             "<td class=\"select\">");
        $ifc->set(NULL, "checkbox", $key, $flag, "list[]");
        echo("</td>" .

        //title
             "<td>" .
             "<a href=\"javascript:ifc_post('skills_select','$_key');\">" .
             image("agent/icon_" . ($disabled ? "disabled" : "skills")) . " $title" .
             "</a>" .
             "</td>" .

        //description
             "<td class=\"br\">" .
             x($value["description"] ?? "") .
             "</td>" .
             "</tr>");
    };

    ifc_table_close();

    echo("</td>");

    //skills settings
    if ($skills_object !== NULL)
    {
        //selected skills entry
        $value = $data->get($skills_object);

        echo("<td>");
        ifc_table_open();

        //header
        echo("<tr>" .
             "<th>" .
             t("settings") .
             "</th>" .
             "</tr>" .

        //settings
             "<tr>" .
             "<td>");

        //description
        $ifc->set(t("description"), "textarea 40x4 w", $value["description"] ?? "", NULL, "description");

        //disabled
        echo("<div class=\"bar\">");
        $ifc->set(t("disabled"), "checkbox", TRUE, isset($value["disabled"]), "disabled");

        //buttons
        echo("<div>");

        //show button
        $ifc->set(
            t("command_show"),
            "button",
            "javascript:load_page('" .
            q(cms_url(["ifc_page"      => CMS_IFC_PAGE,
                       "ifc_message"   => "skills_display",
                       "skills_object" => $skills_object])) . "');");

        //save button
        $ifc->set(t("command_save"), "button", "skills_set");
        echo("</div>" .
             "</div>");

        //content
        $buffer = mcp::strip_frontmatter(read_file($path . $skills_object));
        $ifc->set(t("content"), "textarea 40x12 w", $buffer, NULL, "content");

        echo("</td>" .
             "</tr>");
        ifc_table_close();
        echo("</td>");
    };

    echo("</tr>" .
         "</table>");

    $ifc->close();

case "eval":
//..................................................................................................

    if (! cms_load("agent_eval") || ! ($eval = new agent_eval())->enabled) break;

    //measure list
    $list =
        ["count"       => [t("tasks"),             ""],
         "reliability" => [t("reliability"),       "%"],
         "proficiency" => [t("tool_proficiency"),  "%"],
         "rating"      => [t("effectiveness"),     "%"],
         "speed"       => [t("duration_per_step"), " s"],
         "efficiency"  => [t("tokens_per_step"),   ""]];

    //sync settings
    cms_cache_sync($order, "agent." . CMS_USER . ".eval_order", 5);

    //order column and direction
    $order  = (int)$order;
    if (($order < 0) || ($order >= (count($list) + 1) * 2)) $order = 5;
    $column = ["name", ...array_keys($list)][$order >> 1];
    $sign   = ($order & 1) ? -1 : 1;

    //measures per agent and day
    $list_agent = $agent_list();
    [$list_value, $list_day] = $eval->evaluate($operator ? NULL : array_keys($list_agent), $error) ?: [FALSE, FALSE];
    if ($list_value === FALSE) { $ifc_response = t("msg_error") . x($error); break; }; //error

    //display
    $ifc = new ifc(
        $ifc_response,
        $ifc_page,
        [t("command_close") . "|agent/command_cancel" => NULL],
        ["order" => $order],
        "eval",
        t("evaluation"));

?><script>

function o(value)
{
    ifc_set("order", value);
    ifc_post();
};

</script><?php

    //sort
    uksort($list_value, ($flag = $column === "name") ?
        fn($a, $b) => strnatcasecmp($agent_name($a), $agent_name($b)) * $sign :
        fn($a, $b) => (($list_value[$a][$column] ?? -INF) <=> ($list_value[$b][$column] ?? -INF)) * $sign);

    //daily values per measure
    $list_step = [];
    foreach ($list_day AS $array)
        foreach ($array AS $value)
            foreach (array_keys($list) AS $key)
                if ($value[$key] !== NULL) $list_step[$key][] = $value[$key];

    //scale maximum
    $max = [];
    foreach ($list AS $key => [, $unit])
    {
        //percent
        if ($unit === "%") { $max[$key] = 100; continue; };

        //95th percentile
        $array = $list_step[$key] ?? [];
        sort($array, SORT_NUMERIC);
        $value = $array ? $array[(int)ceil(0.95 * count($array)) - 1] : 0;

        //round up
        $max[$key] = 0;
        if ($value > 0)
        {
            $power = 10 ** floor(log10($value));
            foreach ([1, 2, 4, 6, 8, 10] AS $factor)
                if (($max[$key] = $factor * $power) >= $value) break;
        };
    };

    //graph geometry
    $width  = 500;
    $height = 50;
    $border = 0.25;
    $start  = $eval->limit - 1;
    $step   = $width / max(1, $start);
    $time   = time() + (int)date("Z"); //local time

    //horizontal line
    $line = fn($y, $class = "") =>
            "<line" . (($class === "") ? "" : " class=\"$class\"") . " " .
                      "x1=\"-$border\" " .
                      "y1=\"$y\" " .
                      "x2=\"" . ($width + $border) . "\" " .
                      "y2=\"$y\"/>";

    //create grid
    $grid = "<g class=\"agent-grid\">" .
            $line($height);

    $scale = "";
    foreach ([0.25, 0.5, 0.75, 1] AS $fraction)
    {
        //scale line
        $y     = $height * (1 - $fraction);
        $grid .= $line($y);

        //scale labels
        $scale .= "<text class=\"agent-scale\" " .
                        "y=\"$y\" " .
                        "dy=\"1.25em\" " .
                        "text-anchor=\"end\">" .
                  "<tspan>" .
                  x(format_number(100 * $fraction, TRUE, 1) . "%") .
                  "</tspan>";

        foreach ($list AS $key => [, $unit])
            if (($unit !== "%") && $max[$key]) //no values -> skip
                $scale .= "<tspan class=\"agent-measure-$key\">" .
                          x(format_number($max[$key] * $fraction, TRUE, 1) . $unit) .
                          "</tspan>";

        $scale .= "</text>";
    };

    //week lines
    for ($day = $start - (8 - gmdate("N", $time - $start * 86400)) % 7; $day >= 0; $day -= 7)
    {
        $x     = round(($start - $day) * $step, 2);
        $grid .= "<line x1=\"$x\" " .
                       "y1=\"0\" " .
                       "x2=\"$x\" " .
                       "y2=\"$height\"/>";
    };

    $grid .= "</g>";

    //agent graph
    $graph = function($array, $average)
             use ($list, $max, $time, $start, $step, $width, $height, $border, $line, $grid, $scale)
    {
        //day area size
        static $size = "y=\"-$border\" " .
                       "width=\"" . round($step, 2) . "\" " .
                       "height=\"" . ($height + $border * 2) . "\"";

        //earliest day first
        krsort($array);

        //day details
        $buffer = "";
        foreach ($array AS $day => $value)
        {
            //date and measures
            $date  = $time - $day * 86400;
            $title = weekday(gmdate("w", $date)) . " " . gmdate(t("date_format"), $date);

            foreach ($list AS $key => [$label, $unit])
                if ($value[$key] !== NULL)
                    $title .= "\n$label: " . format_number($value[$key], TRUE, 1) . $unit;

            $buffer .= "<rect x=\"" . round(($start - $day - 0.5) * $step, 2) . "\" $size>" .
                       "<title>" .
                       x($title) .
                       "</title>" .
                       "</rect>";
        };

        $buffer .= $grid;

        //tasks per day
        $average["count"] /= count($array);

        //point coordinates
        $pos = fn($x, $y) => round($x, 2) . "," . round($y, 2);

        //measure lines
        foreach (array_keys($list) AS $key)
        {
            //vertical position
            $level = fn($value) => $height * (1 - ($max[$key] ? min($value, $max[$key]) / $max[$key] : 0));

            //average
            if ($average[$key] !== NULL)
                $buffer .= $line(round($level($average[$key]), 2), "agent-measure-$key agent-average");

            //points
            $point = [];
            foreach ($array AS $day => $value)
            {
                if ($value[$key] === NULL) continue; //no value -> skip
                $point[] = [($start - $day) * $step, $level($value[$key])];
            };

            //set day before first value to zero
            if ($point) array_unshift($point, [$point[0][0] - $step, $height]);

            //curve through points
            $path = $point ? "M" . $pos(...$point[0]) : "";
            foreach (monotone_curve($point) AS [$x1, $y1, $x2, $y2, $x, $y])
                $path .= " C" . $pos($x1, $y1) . " " . $pos($x2, $y2) . " " . $pos($x, $y);

            $buffer .= "<path class=\"agent-measure-$key\" " .
                             "d=\"$path\"/>";
        };

        $buffer .= $scale; //scale labels

        return "<svg xmlns=\"http://www.w3.org/2000/svg\" " .
                    "class=\"agent-graph\" " .
                    "viewBox=\"-$border -$border " . ($width + $border * 2) . " " . ($height + $border * 2) . "\">" .
               $buffer .
               "</svg>";
    };

    //graph style
    echo("<style>");

    //measure colors and visibility
    $percent = "";
    $i       = 0;
    foreach ($list AS $key => [, $unit])
    {
        $hide = ":has(INPUT.agent-measure-$key:not(:checked))";
        echo(".agent-measure-$key { --color: lch(calc(80% * var(--ifc-color-factor)) 40 " . round(360 * $i++ / count($list)) . "); }" .
             "TABLE$hide SVG.agent-graph .agent-measure-$key { DISPLAY: none; }");
        if ($unit === "%") $percent .= $hide;
    };

    echo("TABLE$percent SVG.agent-graph TSPAN:not([class]) { DISPLAY: none; }" .
         "SVG.agent-graph { BACKGROUND: var(--ifc-color-bg-iframe); DISPLAY: block; MARGIN: calc(-1 * var(--ifc-padding)); OVERFLOW: clip; USER-SELECT: none; }" .
         "SVG.agent-graph rect { FILL: var(--ifc-color-bg-input); }" .
         "SVG.agent-graph rect:hover { FILL: var(--ifc-color-highlight2); }" .
         "SVG.agent-graph :is(line, path) { STROKE-WIDTH: 0.5; }" .
         "SVG.agent-graph .agent-grid line { STROKE: color-mix(in srgb, var(--ifc-color), transparent 75%); STROKE-DASHARRAY: 1.5, 1; }" .
         "SVG.agent-graph .agent-average { STROKE: color-mix(in srgb, var(--color), transparent 50%); STROKE-DASHARRAY: 0.75, 0.5; }" .
         "SVG.agent-graph path { FILL: none; STROKE: var(--color); STROKE-LINECAP: round; STROKE-LINEJOIN: round; }" .
         "SVG.agent-graph text { FILL: var(--ifc-color); FONT-SIZE: 5px; PAINT-ORDER: stroke; STROKE: var(--ifc-color-bg-input); STROKE-LINEJOIN: round; STROKE-WIDTH: 0.75; }" .
         "SVG.agent-graph tspan[class] { FILL: var(--color); }" .
         "SVG.agent-graph:hover text { OPACITY: 0; }" .
         "SVG.agent-graph :is(.agent-grid, .agent-average, path, text) { POINTER-EVENTS: none; }" .
         "</style>");

    //agent list
    ifc_table_open();

    //header

    $i = 0;
    echo("<tr>");
    foreach (["name" => [t("agent")]] + $list AS $key => [$label])
    {
        echo("<th>");

        //measure marker
        if ($key !== "name")
        {
            $checked = ($flag || ($key === $column)) ? "checked " : "";
            echo("<input type=\"checkbox\" " .
                        $checked .
                        "class=\"agent-measure-$key\" " .
                        "onchange=\"agent_update();\">");
        };

        //order button
        $ifc->set(
            $label .                                       //label
            ([$i => " ↗", $i + 1 => " ↘"][$order] ?? ""), //order direction
            "button",
            "javascript:o(" . (($order === $i) ? $i + 1 : $i) . ");");
        echo("</th>");
        $i += 2;
    };
    echo("</tr>");

    //body
    foreach ($list_value AS $agent => $value)
    {
        echo("<tr>" .

        //agent
             "<td>" .
             "<a href=\"javascript:ifc_post('select', '" . qrx(CMS_SUPERUSER . ".$agent") . "');\">" .
             image("agent/icon_user") . " " . x($agent_name($agent)) .
             "</a>" .
             "</td>");

        //measures
        foreach ($list AS $key => [, $unit])
            echo("<td>" .

            //no value
                 (($value[$key] === NULL) ? "–" :

            //beam for percent unit
                 (($unit !== "%") ? "" :
                 "<div class=\"beam\" " .
                      "style=\"--width:$value[$key]\">" .
                 "</div> ") .

            //value
                 x(format_number($value[$key], TRUE, 1) . $unit)) .

            //rating count
                 ((($key !== "rating") || ! $value["rating_count"]) ? "" :
                 " (" . x(format_number($value["rating_count"])) . ")") .

                 "</td>");

        //graph
        echo("</tr>" .
             "<tr>" .
             "<td colspan=\"" . (count($list) + 1) . "\">" .
             $graph($list_day[$agent], $value) .
             "</td>" .
             "</tr>");
    };

    ifc_table_close();

?><script data-agent-info="ignore">

function agent_update()
{
    for (const graph of document.querySelectorAll("SVG.agent-graph"))
    {
        const line = [...graph.querySelectorAll("TEXT.agent-scale")];
        let x      = -1.25;

        for (let i = 0; i < line[0].children.length; i++)
        {
            const width = Math.max(...line.map((text) => text.children[i].getComputedTextLength()));
            if (! width) continue;

            x += width + 2.5;
            line.forEach((text) => text.children[i].setAttribute("x", x.toFixed(2)));
        };
    };
};

agent_update();

</script><?php

    $ifc->close();

case "select":
//..................................................................................................

    $agent_process_object($ifc_param ??= CMS_SUPERUSER);
    break;

case "display":
//..................................................................................................

    if (stre($id)) exit();

    //flag active run
    $flag = "agent.active." . CMS_USER . ".$object";
    cms_daemon_exists("agent.run.$object") ? cms_flag_set($flag) : cms_flag_del($flag);

    $path = agent_path($owner, $user, $id) . ".json";
    if (! is_file($path)) exit();

    $file_dir = substr($path, 0, -strlen(".json")) . "/";

    $array    = [];
    $pending  = [];
    $boundary = "";
    $from     = max((int)($from ?? -1), -1);
    $to       = max((int)($to   ?? -1), -1);
    $i        = 0;

    //read turn queue of latest range
    $agent = new agent($user, $owner, $id);
    $queue_list = ($to === -1) ? $agent->queue_list() : [];

    $hfile = fopen($path, "rb");
    if ($hfile === FALSE) exit();

    flock($hfile, LOCK_SH);

    //format token usage
    $usage_format = function($usage)
    {
        if (! array_sum($usage)) return "";
        return format_number($usage["input"] ?? 0) .
               (($usage["cache"] ?? 0) ? " (" . t("tokens_cache") . ": " . format_number($usage["cache"]) . ")" : "") .
               " ➞ " . format_number($usage["output"] ?? 0) . " " . t("tokens");
    };

    //prescan pending list and boundary before displayed range
    $prescan = function($line) use (&$pending, &$boundary)
    {
        if (! preg_match("/^\{\"time\":\d+,\"index\":\d+,\"type\":\"(message|result)\"/", $line)) return;

        //no tool call
        if (strpos($line, "\"tools\"") === FALSE)
        {
            if (strpos($line, "\"total\":") !== FALSE) $boundary = $line; //reply
            return;
        };

        //decode line
        $json = json_decode($line, TRUE);
        if (! is_array($json)) return;

        //message
        if (($json["type"] ?? "") === "message")
        {
            foreach ((array)($json["tools"] ?? []) AS $entry)
                if (! isset($entry["result_path"])) $pending[$entry["id"]] = $entry;

            return;
        };

        //result
        foreach ((array)($json["tools"] ?? []) AS $entry)
            unset($pending[$entry["id"] ?? ""]);
    };

    //render detail block
    $display_detail = function($class, $label, $text, $info = "", $head = "") use (&$queue)
    {
        echo("<details class=\"agent-$class" . ($queue ? " agent-queue" : "") . "\">" .
             "<summary>" .
             x($label) .
             (nstre($info) ? " (" . x($info) . ")" : "") .
             "</summary>" .
             (nstre($head) ? x($head) . "<hr>" : "") .
             x($text) .
             "</details>");
    };

    //render tool call with input and result
    $display_tool = function($call, $text, $error, $index) use ($display_detail, $agent_rating, &$queue)
    {
        $name  = $call["name"]  ?? "";
        $input = $call["input"] ?? "";
        $size  = format_bytesize(strlen($text));
        if (isset($call["input_size"])) $size = format_bytesize($call["input_size"]) . " ➞ $size";

        $display_detail(
            $error ? "error" : "result",
            (stre($name) ? t("tool_call") : ucfirst(preg_replace("/_+/", " ", $name))),
            $text,
            $size,
            $input);

        //completed task rating
        if (! $error && ! $queue && streq($name, "task_completed")) echo($agent_rating($index));
    };

    $usage_total = "";
    while (($line = fgets($hfile)) !== FALSE)
    {
        //latest total usage
        if (strpos($line, "\"total\":") !== FALSE) $usage_total = $line;

        //entry without display
        if (! preg_match("/^\{\"time\":\d+,\"index\":\d+,\"type\":\"(system|message|result|stop)\"/", $line))
        {
            $i++;
            continue;
        };

        if (($to !== -1) && ($i > $to)) continue; //outside range

        if (($from === -1) || ($i >= $from))
        {
            $array[$i] = $line;
            if (($from === -1) && (count($array) > 50))
            {
                $prescan($array[array_key_first($array)]);
                unset($array[array_key_first($array)]);
            };
        }

        //preceding lines
        else
        {
            $prescan($line);
        };

        $i++;
    };

    fclose($hfile);
    $agent->queue?->close();

    if (blank($array) && ($to !== -1)) exit(); //no previous

    //total usage at last reply before range
    $usage_prev = json_decode($boundary, TRUE)["total"] ?? [];

    //unsupported or disabled capabilities
    $record     = (new data("#system/permission"))->get("user.$user");
    $capability = split_ws(($record["capability_unsupported"] ?? "") . " " . ($record["capability_disabled"] ?? ""));

    //attachments of last reply as default without text output
    $attach = [];
    if (($to === -1) && in_array("text", $capability, TRUE))
    {
        foreach (array_reverse($array, TRUE) AS $i => $value)
        {
            $json = json_decode($value, TRUE);
            if (($json["type"] ?? "") !== "message") continue;
            if (($json["from"] ?? "") === "user.$user")
                $attach[$i] = agent::attachment_reference($json["attachment"] ?? []);
            break;
        };
    };

    //return delivered range lines plus status
    echo(array_key_first($array) . "\n" .
         array_key_last($array) . "\n" .
         $usage_format(json_decode($usage_total, TRUE)["total"] ?? []) . "\n");

    //context lines then queued entries
    foreach ([FALSE, TRUE] AS $queue)
    foreach ($queue ? $queue_list : $array AS $i => $value)
    {
        $json = $queue ? $value : json_decode($value, TRUE);
        if (! is_array($json)) continue; //entry corrupted

        $type = $json["type"];
        $time = (int)$json["time"];
        $from = $json["from"] ?? "";         //system | tool | user.{username}
        $role = $json["data"]["role"] ?? ""; //system | user | assistant | model | tool
        $text = agent::extract_text($json["data"] ?? NULL, $json["text_path"] ?? "");

        //add attachment section
        if (isset($json["attachment"]))
            $text = agent::attachment_text($text, $json["attachment"], FALSE, streq($role, "user"));

        //append empty info to non-user text
        if (nstreq($role, "user")) $text .= CMS_AGENT_INFO_SEPARATOR;

        //extract info
        $info = "";
        if (preg_match("/^(.*)" . CMS_AGENT_INFO_SEPARATOR . "(.*)$/su", $text, $match))
        {
            $text    = $match[1];
            $info    = $match[2];
        };

        //collect file previews
        $preview = [];
        preg_match_all("/context:" . preg_quote("$owner/$id", "/") . "\/([^\/`<>()\[\]\s]+)/", $text, $match);
        foreach (array_unique($match[1]) AS $file)
        {
            $file      = rawurldecode($file);
            $file_path = $file_dir . encode_filename($file);
            if (! is_file($file_path)) continue; //no file

            //scale image file
            $url = image_processor::cache_url($file_path);
            if (($_url = image_process($url, 65, 65, NULL, FALSE, FALSE)) !== $url) $preview[$file] = $_url;
        };

        switch ($type)
        {
        case "system":
//..................................................................................................

            $display_detail("system", t("system_prompt"), $text);
            break;

        case "message":
//..................................................................................................

            //system prompt
            if (streq($role, "system")) { $display_detail("system", t("system_prompt"), $text); break; };

            //reasoning
            $reasoning = (string)($json["reasoning"] ?? "");
            if (nstre($reasoning)) $display_detail("reasoning", t("reasoning"), $reasoning);

            //info
            if (nstre($info)) $display_detail("info", t("info"), $info);

            //tool calls
            foreach ((array)($json["tools"] ?? []) AS $entry)
            {
                //provider executes mcp
                if (isset($entry["result_path"]))
                {
                    $display_tool(
                        $entry,
                        agent::extract_text(
                            array_get_path($json["data"] ?? NULL, $entry["result_path"]),
                            $entry["text_path"] ?? ""),
                        $entry["error"] ?? FALSE,
                        $json["index"]);
                    continue;
                };

                //pwnc executes mcp
                $pending[$entry["id"]] = $entry;
            };

            //token usage
            $usage = "";
            if (isset($json["total"]) && ! isset($json["tools"]))
            {
                $delta = [];
                foreach ($json["total"] AS $key => $count)
                    $delta[$key] = $count - ($usage_prev[$key] ?? 0);

                $usage      = $usage_format($delta);
                $usage_prev = $json["total"];
            };

            if (stre($text)) break;

            echo("<div class=\"" . (streq($role, "user") ? "agent-message" : "agent-response") .
                                   ($queue               ? " agent-queue"  : "") . "\"" .
                 (isset($json["queue"]) ? " data-queue=\"" . x($json["queue"]) . "\"" : "") . ">" .
                 "<div class=\"agent-name\">" .
                 x(permission_get_name(permission_remove_prefix($from), $from)) .
                 "</div>" .
                 (stre($usage) ? "" :
                 "<div class=\"agent-usage\">" .
                 x($usage) .
                 "</div>") .
                 "<div class=\"agent-date\">" .
                 date(t("short_datetime_format"), $time) .
                 (($queue && ($operator || streq($from, "user." . CMS_USER))) ?
                 "<button type=\"button\" " .
                         "onclick=\"agent_queue_remove('" . qrx($json["queue"]) . "'," .
                                                       "this.closest('.agent-message'));\">" .
                 "×" .
                 "</button>" : "") .
                 "</div>" .
                 "<div class=\"agent-text text\"" .
                 ($preview              ? " data-preview=\"" . x(json_encode($preview)) . "\""   : "") .
                 (($attach[$i] ?? NULL) ? " data-attach=\"" . x(json_encode($attach[$i])) . "\"" : "") . ">" .
                 nl2br(x($text)) .
                 "</div>" .
                 "</div>");
            break;

        case "result":
//..................................................................................................

            $path = $json["text_path"] ?? "";
            $pos  = strpos($path, "/*"); //marks group

            //ungrouped
            if ($pos === FALSE)
            {
                $blocks = [$json["data"] ?? NULL];
            }

            //grouped
            else
            {
                $blocks = array_get_path($json["data"] ?? NULL, substr($path, 0, $pos));
                $path   = substr($path, $pos + 3);
                if (! is_array($blocks)) $blocks = [];
            };

            $list = $json["tools"] ?? [];
            foreach ($blocks AS $index => $block)
            {
                //match result to call by id
                $call_id = $list[$index]["id"] ?? "";
                $display_tool(
                    $pending[$call_id] ?? NULL,
                    agent::extract_text($block, $path),
                    $list[$index]["error"] ?? FALSE,
                    $json["index"]);
                unset($pending[$call_id]);
            };
            break;

        case "stop":
//..................................................................................................

            echo("<div class=\"agent-" . ($json["data"]["error"] ? "error" : "stop") . "\">" .
                 x($json["data"]["reason"]) .
                 "</div>");
        };
    };

    exit();

case "file":
//..................................................................................................

    if (stre($id) || stre($agent_file)) exit();

    //file path
    $path = agent_path($owner, $user, $id) . "/" . encode_filename($agent_file);
    if (! is_file($path)) exit();

    //display image
    if (isset($agent_view) && in_array(file_extension($path), ["gif", "jpg", "jpeg", "png", "webp"], TRUE))
    {
        header("Content-Type: " . get_mime_type($path));
        readfile($path);
        exit();
    };

    //send file
    download($path, file_name($agent_file_name ?? $agent_file));
    exit();

case "send":
//..................................................................................................

    //references to earlier attachments
    $reference = (array)json_decode($agent_attach_reference, TRUE);
    if (stre($user) || (blank($ifc_param) && blank($ifc_file1_name) && ! $reference)) exit();

    $agent = new agent($user, $owner, $id);

    //check uploads
    $error = UPLOAD_ERR_OK;
    foreach ($ifc_file1_name ?? [] AS $key => $value)
        if (($error = (int)($ifc_file1_error[$key] ?? UPLOAD_ERR_NO_FILE)) !== UPLOAD_ERR_OK) break;

    //store attachments
    if ($error === UPLOAD_ERR_OK)
    {
        foreach ($ifc_file1_name ?? [] AS $key => $value)
        {
            if ($agent->attach_upload($ifc_file1[$key], $value)) continue;

            //store failed
            $error = UPLOAD_ERR_CANT_WRITE;
            break;
        };
    };

    //upload failed
    if ($error !== UPLOAD_ERR_OK)
    {
        echo("0\n" .
             x(in_array($error, [UPLOAD_ERR_INI_SIZE, UPLOAD_ERR_FORM_SIZE], TRUE) ?
               sprintf(t("err_upload_limit"), format_bytesize($upload_limit)) :
               ($agent->error ?? "")) .
             "\n");
        exit();
    };

    //attach references
    foreach ($reference AS $uri => $name)
    {
        if ($agent->attach_reference($uri, $name)) continue;

        //reference failed
        $agent->detach();
        echo("0\n" . x($agent->error ?? "") . "\n");
        exit();
    };

    //send message with info
    $ifc_param = agent::info_append($ifc_param, agent::info_stripchar($context));
    $flag      = $agent->send_message($ifc_param, CMS_USER);

    //flag active run
    if ($flag) cms_flag_set("agent.active." . CMS_USER . ".$owner.$user." . $agent->id);

    echo($flag ?
         "1\n" . (stre($id) ? "$owner.$user." . $agent->id : "") . "\n" :
         "0\n" . x($agent->error ?? "") . "\n");
    exit();

case "queue_remove":
//..................................................................................................

    if (stre($id)) exit();

    $agent = new agent($user, $owner, $id);
    echo($agent->queue_remove($queue_id, $operator ? NULL : CMS_USER) ? "1" : "0");
    exit();

case "rate":
//..................................................................................................

    if (stre($id) || ! cms_load("agent_eval")) exit();

    //retrieve task
    $eval = new agent_eval();
    $task = $eval->get_task($user, $id, (int)$rating_index);
    if (! $task) exit();

    //set rating
    $eval->rate($user, $id, (int)$task["id"], $rating_value);

    //output
    echo($agent_rating($rating_index));
    exit();

case "compact_view":
//..................................................................................................

    cms_cache("agent." . CMS_USER . ".compact_view", $ifc_param ? TRUE : "", TRUE);
    exit();

case "interrupt":
//..................................................................................................

    if (nstre($id)) echo(agent::interrupt($owner, $user, $id) ? t("msg_done") : t("msg_error"));
    exit();

case "delete":
//..................................................................................................

    if (stre($id) || ! $operator) break;

    if (agent::delete($owner, $user, $id))
    {
        $agent_process_object("$owner.$user");
        $ifc_response = t("msg_done");
        break;
    };

    $ifc_response = t("msg_error");
};

//==================================================================================================
//   MAIN DISPLAY
//==================================================================================================

//accessible agents
$list_agent = $agent_list();

//permission
ifc_permission(
    [""          => t("access"),
     ".operator" => t("operator")] +
    (stre($user) ? [] : ["agent.$user" => t("agent") . ": " . $agent_name($user)]));

//menu
$menu = [];
if (nstre($id))
{
    $menu[t("interrupt_run") . "|agent/command_cancel"] = "javascript:agent_run_interrupt();";
    if ($operator) $menu[t("delete_chat") . "|agent/command_delete"] = "#delete";
};
if ($operator)
{
    $menu[t("mcp") .    "|agent/icon_tool"]   = "mcp";
    $menu[t("skills") . "|agent/icon_skills"] = "skills";
};
if ($list_agent) $menu[t("evaluation") . "|agent/icon_eval"] = "eval";

//display
//..................................................................................................

$ifc = new ifc(
    $ifc_response,
    $ifc_page,
    $menu ?: NULL,
    ["context" => $context ?? NULL]);

echo("<div class=\"agent-layout\">" .
     "<div>");

//owner selection
//..................................................................................................

if ($operator)
{
    $array = [CMS_SUPERUSER => TRUE];

    //collect owners
    if (
         is_dir(CMS_AGENT_DATA_PATH)
         &&
         (($hdir = opendir(CMS_AGENT_DATA_PATH)) !== FALSE)
       )
    {
        while (($file_object = readdir($hdir)) !== FALSE)
        {
            if (($file_object === ".") || ($file_object === "..")) continue;
            if (! is_dir(CMS_AGENT_DATA_PATH . $file_object))      continue;

            $array[decode_filename($file_object)] = TRUE;
        };

        closedir($hdir);
    };

    //display
    ifc_popover_open(permission_get_name($owner, $owner) . "|agent/icon_owner");
    echo("<div class=\"label\">");

    foreach ($array AS $value => $_)
    {
        $name = x(permission_get_name($value, $value));
        if ($value === $owner) $name = "<strong>$name</strong>";
        echo("<a href=\"javascript:s('" . qrx($value) . "');\">" .
             $name .
             "</a><br>");
    };

    echo("</div>");
    ifc_popover_close();
};

//user selection
//..................................................................................................

//collect agents
$array = streq($owner, CMS_SUPERUSER) ? $list_agent : [];

//collect directories
if (
     $operator
     &&
     is_dir($path = CMS_AGENT_DATA_PATH . encode_filename($owner) . "/")
     &&
     (($hdir = opendir($path)) !== FALSE)
   )
{
    while (($file_object = readdir($hdir)) !== FALSE)
    {
        if (($file_object === ".") || ($file_object === "..")) continue;
        if (! is_dir($path . $file_object))                    continue;

        $value = decode_filename($file_object);
        $array[$value] ??= $agent_name($value);
    };

    closedir($hdir);
};

//display
if ($array)
{
    ifc_popover_open((stre($user) ? t("agent") : $agent_name($user)) . "|agent/icon_user");
    echo("<div class=\"label\">");

    foreach ($array AS $value => $name)
    {
        $name = x($name);
        if ($value === $user) $name = "<strong>$name</strong>";
        echo("<a href=\"javascript:s('" . qrx("$owner.$value") . "');\">" .
             $name .
             "</a><br>");
    };

    echo("</div>");
    ifc_popover_close();
};

//chat selection
//..................................................................................................

//collect
$heap = new class extends \SplMinHeap
{
    protected function compare(mixed $a, mixed $b): int
    {
        return $b[0] <=> $a[0];
    }
};

foreach ((nstre($user) ? [$user => TRUE] : $array) AS $key => $_)
{
    if (
         ! is_dir($path = agent_path($owner, $key))
         ||
         (($hdir = opendir($path)) === FALSE)
       )
        continue;

    while (($file_object = readdir($hdir)) !== FALSE)
    {
        if (($file_object === ".") || ($file_object === "..")) continue;
        if (! is_file($path . $file_object))                   continue;
        if (! preg_match("/^(.+)\.json$/i", $file_object, $m)) continue;

        $heap->insert([filemtime($path . $file_object), $m[1], $key]);
        if ($heap->count() > 100) $heap->extract();
    };

    closedir($hdir);
};

$chat_list = array_reverse(iterator_to_array($heap, FALSE));

//retrieve context summaries
$eval = cms_load("agent_eval") ? new agent_eval() : NULL;
$eval?->add_summaries($chat_list);

//display
if (nstre($user) && $chat_list)
{
    ifc_popover_open(t("chat") . "|agent/icon_run");

    $ifc->set(t("command_new"), "button b", "javascript:s('" . qx("$owner.$user.") . "');");
    echo("<div class=\"label\">");

    foreach ($chat_list AS $value)
    {
        $name = isset($value[3]) ? strabridge($value[3]) : $value[1];
        $name = x("$name (" . friendly_date($value[0]) . ")");
        if ($id === $value[1]) $name = "<strong>$name</strong>";
        echo("<a href=\"javascript:s('" . qrx("$owner.$user." . $value[1]) . "');\">" .
             $name .
             "</a><br>");
    };

    echo("</div>");
    ifc_popover_close();
};

//settings
$compact_view = FALSE;
if (nstre($id))
{
    $compact_view = cms_cache("agent." . CMS_USER . ".compact_view");
    ifc_popover_open(t("settings") . "|agent/icon_settings");
    $ifc->set(t("compact_view"), "checkbox", TRUE, $compact_view, "agent_compact_view");
    ifc_popover_close();
};

$ifc->param("object", $object);

//no chat
if (stre($id))
{
    echo("<br>");
    $ifc->set(
        $array ?
        (stre($user) ? t("chat_hint_select_agent") : t("chat_hint_message")) :
        t("chat_hint_no_agents"),
        "info");

    //recent chat list
    $recent = "";
    if ($chat_list)
    {
        $recent = "<br><span class=\"element\">";
        foreach (array_slice($chat_list, 0, 25) AS $value)
        {
            $recent .=
                "<a href=\"javascript:s('" . qrx("$owner.$value[2].$value[1]") . "');\">" .
                image("agent/icon_run") . " " . x($value[3] ?? $value[1]) .
                "</a> " .
                "(" . x(friendly_date($value[0])) . (nstre($user) ? "" : ", " .
                "<a href=\"javascript:s('" . qrx("$owner.$value[2]") . "');\">" .
                image("agent/icon_user") . " " . x($agent_name($value[2])) .
                "</a>") .
                ")<br>";
        };
        $recent .= "</span>";

        //no agent selected
        if (stre($user)) echo($recent);
    };
}

//chat selected
else
{

?><script>

function agent_run_interrupt()
{
    asr_send("<?php echo(q(cms_url(["ifc_page"    => CMS_IFC_PAGE,
                                    "ifc_message" => "interrupt",
                                    "object"      => $object])));?>",
             (value) => ifc_response(value));
};

function agent_queue_remove(id, element)
{
    asr_send("<?php echo(q(cms_url(["ifc_page"    => CMS_IFC_PAGE,
                                    "ifc_message" => "queue_remove",
                                    "object"      => $object,
                                    "queue_id"    => "\x1B%id%"])));?>"
             .replace("%id%", id),
             (value) => (value === "1") ? element.remove() : agent_display_update());
};

function agent_rate(index, value, element)
{
    asr_send("<?php echo(q(cms_url(["ifc_page"     => CMS_IFC_PAGE,
                                    "ifc_message"  => "rate",
                                    "object"       => $object,
                                    "rating_index" => "\x1B%index%",
                                    "rating_value" => "\x1B%value%"])));?>"
             .replace("%index%", encodeURIComponent(index))
             .replace("%value%", encodeURIComponent(value)),
             (value) => { if (value) element.outerHTML = value; });
};

</script><?php
};

echo("</div>" .

//chat display
//..................................................................................................

     "<div id=\"agent-display\"" . ($compact_view ? " class=\"agent-compact-view\"" : "") . ">" .
     "<button id=\"agent-speak\" " .
             "type=\"button\">" .
     "</button>" .
     "</div>");

?><script>

function s(index)
{
    ifc_post("select", index);
};

</script><?php

//message input
//..................................................................................................

echo("<div>");

if (nstre($user))
{
    echo("<div id=\"agent-attach-display\">" .
         "</div>" .
         "<textarea id=\"agent-input\" " .
                   "placeholder=\"" . x(t("input_help")) . "\">" .
         "</textarea>" .
         "<svg id=\"agent-glow\">" .
         "<rect pathLength=\"100\"/>" .
         "</svg>" .
         "<button id=\"agent-attach\" " .
                 "type=\"button\">" .
         "</button>" .
         "<button id=\"agent-speech\" " .
                 "type=\"button\">" .
         "</button>" .
         "<button id=\"agent-send\" " .
                 "type=\"button\" " .
                 "tabindex=\"-1\">" .
         "</button>" .
         "<div id=\"agent-status\">" .
         "</div>");

    header("Permissions-Policy: microphone=(self), on-device-speech-recognition=(self)");

?><script>

const agent_attach_limit = <?php echo($upload_limit);?>;
const agent_display_url = "<?php echo(q(cms_url(
    ["ifc_page"    => CMS_IFC_PAGE,
     "ifc_message" => "display",
     "object"      => $object,
     "from"        => "\x1B%from%",
     "to"          => "\x1B%to%"])));?>";
const agent_compact_view_url = "<?php echo(q(cms_url(
    ["ifc_page"    => CMS_IFC_PAGE,
     "ifc_message" => "compact_view",
     "ifc_param"   => "\x1B%value%"])));?>";
const agent_send_url = "<?php echo(q(cms_url(
    ["ifc_page"    => CMS_IFC_PAGE,
     "ifc_message" => "send",
     "object"      => $object])));?>";
const agent_file_url = "<?php echo(q(cms_url(
    ["ifc_page"    => CMS_IFC_PAGE,
     "ifc_message" => "file",
     "object"      => $object,
     "agent_file"  => "\x1B%file%"])));?>";
const agent_file_prefix = "context:<?php echo(q("$owner/$id"));?>/";
const agent_text = {
    attachment_use               : "<?php echo(q(t("attachment_use")));?>",
    command_download             : "<?php echo(q(t("command_download")));?>",
    msg_error                    : "<?php echo(q(t("msg_error")));?>",
    err_upload_limit             : "<?php echo(q(sprintf(t("err_upload_limit"), format_bytesize($upload_limit))));?>",
    input_help_speak             : "<?php echo(q(t("input_help_speak")));?>",
    input_help_speech            : "<?php echo(q(sprintf(t("input_help_speech"),
                                                         t("voice_command_wake"),
                                                         t("voice_command_send"),
                                                         t("voice_command_delete_sentence"),
                                                         t("voice_command_delete"),
                                                         t("voice_command_stop"))));?>",
    voice_command_wake           : "<?php echo(q(t("voice_command_wake")));?>",
    voice_command_send           : "<?php echo(q(t("voice_command_send")));?>",
    voice_command_stop           : "<?php echo(q(t("voice_command_stop")));?>",
    voice_command_delete_sentence: "<?php echo(q(t("voice_command_delete_sentence")));?>",
    voice_command_delete         : "<?php echo(q(t("voice_command_delete")));?>"
};

</script><script src="<?php echo(x(CMS_JAVASCRIPT_URL));?>agent.js"></script><?php

};

//agent selected -> recent chat list
if (nstre($user) && stre($id)) echo($recent);

echo("</div>");

$ifc->close();