<?php /*

   PWNC Web Platform
   Copyright © 2026–present Patrick Heyer
   https://pwnc.it

   This software is subject to the included license.
   Please see /LICENSE.md for full details.

*/

namespace cms;

//==================================================================================================
//   MODULE
//==================================================================================================

require("../pwnc.inc");

init($desktop_display);
if (in_array($desktop_display, ["interface", "link"])) $ifc_option = "external";

//load libraries
cms_load("ifc",     TRUE);
cms_load("desktop", TRUE);

//load user
cms_cache_init($user, "desktop." . CMS_USER . ".user", CMS_SUPERUSER, TRUE);

//verify user
if (
     nstreq($user, CMS_SUPERUSER)
     &&
     ! cms_permission(CMS_APPLICATION . "." . $user, NULL, NULL)
   )
    $user = CMS_SUPERUSER;

//store active user
if (nstreq($user, cms_cache("desktop." . CMS_USER . ".user")))
    cms_cache("desktop." . CMS_USER . ".user", $user, TRUE);

define("DESKTOP_USER", $user);
define("DESKTOP_PATH", CMS_DATA_PATH . "#desktop/" . encode_filename(DESKTOP_USER) . "/");

//permission
$data = new data("#system/permission"); //used again later
ifc_permission([""                 => t("access"),
                "." . DESKTOP_USER => $data->get("user." . DESKTOP_USER, "name")]);

switch ($desktop_display)
{
default:
//..................................................................................................

    $desktop = new desktop(DESKTOP_USER);

    init($object, (string)cms_cache("desktop." . DESKTOP_USER . ".object"));
    init($parent, (string)cms_cache("desktop." . DESKTOP_USER . ".parent"));
    init($load,   FALSE);

    $download = FALSE;

    //helper function
    $receiver_list = function() use ($data)
    {
        $array = [];

        $data->move("first");
        while ($key = $data->move("next"))
        {
            if (! permission_is_user($key)) continue;
            $_key = permission_remove_prefix($key);

            if (
                 nstreq($_key, DESKTOP_USER)
                 &&
                 cms_permission(CMS_APPLICATION, NULL, NULL, $_key)
               )
                $array[$data->get($key, "name")] = $_key;
        };

        ksort($array, SORT_NATURAL | SORT_FLAG_CASE);

        return $array;
    };

    //message handling
    switch (CMS_IFC_MESSAGE)
    {
    case "activate":
//..................................................................................................

        if (
             ! $ifc_param
             ||
             streq($desktop->object_type($ifc_param), "container")
           )
        {
            $parent = $ifc_param;
        }
        else
        {
            $object = $ifc_param;
            if (streq($desktop->object_type($object), "file")) $download = TRUE;
            else                                               $load     = TRUE;
        };

        break;

    case "upload":
//..................................................................................................

        if (blank($ifc_file1) || blank($ifc_file1_name))
        {
            $ifc_response = t("msg_error");
            break;
        };

        $array     = [];
        $ifc_param = explode(",", $ifc_param);
        $error     = FALSE;

        foreach (array_combine($ifc_file1, $ifc_file1_name) AS $temp => $name)
        {
            //create object
            if ($_object = $desktop->create_object($parent, "file", $name))
            {
                //set data
                $desktop->object_set($_object, "extension", file_extension($name));
                $desktop->object_set($_object, "x",         $ifc_param[0]);
                $desktop->object_set($_object, "y",         $ifc_param[1]);

                $array[$_object] = $path = $desktop->file_path($_object);

                //move upload
                if (
                     mkpath(dirname($path))
                     &&
                     move_uploaded_file($temp, $path)
                   )
                    continue;
            };

            $error = TRUE;
            break;
        };

        //error -> revert
        if ($error || ! $desktop->save())
        {
            foreach ($array AS $key => $value)
            {
                $desktop->data->del($key);
                if (cms_load("filemanager")) filemanager_delete($value);
            };

            $ifc_response = t("msg_error");
            break;
        };

        $object = array_key_first($array);
        break;

    case "select":
//..................................................................................................

        $object = $ifc_param;
        break;

    case "create":
//..................................................................................................

        $ifc_param = explode(";", $ifc_param);

        if (

        //check type
             in_array($ifc_param[0], ["link", "note", "appointment", "address", "container", "mailbox"])
             &&

        //create object
             ($_object = $desktop->create_object($parent, $ifc_param[0], $ifc_param[1]))
           )
        {
            $object = $_object;
            $load   = nstreq($ifc_param[0], "container");
            break;
        };

        $ifc_response = t("msg_error");
        break;

    case "quickaccess":
//..................................................................................................

        $desktop->object_set($object,
                             "quickaccess",
                             ! $desktop->object_get($object, "quickaccess"));

        if (! $desktop->save()) $ifc_response = t("msg_error");
        break;

    case "rename":
//..................................................................................................

        if ($ifc_param)
        {
            $desktop->object_set($object, "name", $ifc_param);
            if ($desktop->save()) break;
        };

        $ifc_response = t("msg_error");
        break;

    case "drop":
//..................................................................................................

        $ifc_param = explode(",", $ifc_param);
        $desktop->object_set($ifc_param[0], "x", $ifc_param[1]);
        $desktop->object_set($ifc_param[0], "y", $ifc_param[2]);

        if ($desktop->save())
        {
            $object = $ifc_param[0];
            break;
        };

        $ifc_response = t("msg_error");
        break;

    case "move":
//..................................................................................................

        $ifc_param = $ifc_param ? explode(",", $ifc_param) : [$object, $parent];

        //move object
        if ($_object = $desktop->move_object($ifc_param[0], $ifc_param[1]))
        {
            $desktop->object_set($_object, "x", NULL);
            $desktop->object_set($_object, "y", NULL);
            $object = $_object;
            $parent = $ifc_param[1];
            break;
        };

        $ifc_response = t("msg_error");
        break;

    case "delete":
//..................................................................................................

        if (! blank($ifc_param) && $desktop->delete_object($ifc_param))
        {
            if (streq($ifc_param, $object)) $object = NULL;
            break;
        };

        $ifc_response = t("msg_error");
        break;

    case "send":
//..................................................................................................

        //generate receiver list
        $object = $ifc_param;

        if (! $array = $receiver_list())
        {
            $ifc_response = t("msg_error") . t("there_are_no_recipients");
            break;
        };

        //display
        $ifc = new ifc(
            NULL,
            NULL,
            TRUE,
            ["user"   => DESKTOP_USER,
             "object" => $object,
             "parent" => $parent],
             "_send",
            t("copy_to"));

        $ifc->set(t("recipient"), "label");
        $ifc->set($array,         "multiselect 30x15");

        $ifc->close();

    case "_send":
//..................................................................................................

        if (blank($ifc_param1)) break;

        //check receivers
        if (! $ifc_param1 = array_intersect($ifc_param1, $receiver_list()))
        {
            $ifc_response = t("msg_error") . t("there_are_no_recipients");
            break;
        };

        //unknown object or missing library
        if (
             ($list = $desktop->get_children($object)) === NULL
             ||
             ! cms_load("filemanager")
           )
        {
            $ifc_response = t("msg_error");
            break;
        };

        $desktop->data->copy($object);
        $queue = [];
        $count = [];
        $error = FALSE;

        //iterate receivers
        foreach ($ifc_param1 AS $key => $value)
        {
            //receiver desktop
            $_desktop = new desktop($value);

            //wrap copied objects
            $_desktop->data->set_buffer(array_merge(
                [["name"  => date(t("short_datetime_format")) . " " . CMS_NAME,
                  "#type" => "container"]],
                $desktop->data->buffer,
                [["#type" => "/container"]]));

            //insert in mailbox
            $index   = $_desktop->data->seek(["#subtype" => "mailbox"]);
            $wrapper = $_desktop->data->insert($index);

            //copy files
            $buffer = $_desktop->data->buffer;
            $copy   = [];

            //iterate children
            foreach ($list AS $key => $value)
            {
                next($buffer);
                $index = key($buffer);

                switch ($value)
                {
                case "file":

                    $path   = $_desktop->file_path($index);
                    $copy[] = $path;

                    if (! mkpath(dirname($path)))                 break;
                    if (! copy($desktop->file_path($key), $path)) break;
                    continue 2;

                case "mailbox":

                    $source = $desktop->object_path($key);
                    $path   = $_desktop->object_path($index);
                    $copy[] = $path;

                    $count[$key] ??= count(filemanager_collect_recursive($source, $source));
                    if (! $count[$key]) continue 2;

                    if (count(filemanager_copy($source, $path, $source) ?: []) === $count[$key]) continue 2;
                    break;

                default:

                    continue 2;
                };

                $error = TRUE;
                break;
            };

            $queue[] = [$_desktop, $wrapper, $copy];
            if ($error) break;
        };

        //save receiver desktops
        if (! $error)
        {
            foreach ($queue AS [$_desktop])
            {
                if (! $_desktop->data->save(NULL, TRUE))
                {
                    $error = TRUE;
                    break;
                };
            };
        };

        //error -> revert
        if ($error)
        {
            foreach ($queue AS [$_desktop, $wrapper, $copy])
            {
                $_desktop->data->del($wrapper);
                $_desktop->save();
                foreach ($copy AS $path) filemanager_delete($path);
            };
        };

        $ifc_response = $error ? t("msg_error") : t("msg_done");
        break;

    case "__config":
//..................................................................................................

        $ifc_response = t("msg_done");
        break;

    case "_config":
//..................................................................................................

        $superuser    = "user." . CMS_SUPERUSER;
        $ifc_response = NULL;

        //profile
        $profile = FALSE;
        if (nstre(CMS_PROFILE))
        {
            if (
                 ! cms_load("profile")
                 ||
                 ! $profile = ($_profile = new profile(TRUE))->get(CMS_PROFILE)
               )
            {
                $ifc_response = t("msg_error");
                break;
            };
        };

        //password
        while (nstre($ifc_param3))
        {
            //check current password
            $flag     = ! $profile && isset($ifc_param2);
            $password = $profile ?
                        $_profile->get_permission(CMS_USER)["password"] :
                        $data->get("user." . CMS_SUPERUSER, "password");
            if (stre($password)) $password = $flag ? md5("") : hash64("");
            if (nstreq($flag ? md5($ifc_param1) : hash64($ifc_param1), $password))
            {
                $ifc_response = t("msg_error") . t("err_password_wrong");
                break;
            };

            //check new password
            if (nstreq($ifc_param3, $ifc_param4))
            {
                $ifc_response = t("msg_error") . t("err_password_mismatch");
                break;
            };

            //set profile password
            if ($profile)
            {
                $profile->password = $ifc_param3;
                break;
            };

            //encode and save
            $ifc_param3 = hash64($ifc_param3);
            $data->set($ifc_param3, $superuser, "password");

            //set credential
            $ifc_param3 = hash64(cms_salt("password") . $ifc_param3);
            cms_set_cookie(["cms_password" => $ifc_param3]);
            break;
        };

        //email
        if (nstre($ifc_param5) && ! verify_email($ifc_param5))
            $ifc_response ??= t("msg_error") . t("err_email_invalid");
        elseif ($profile)
            $profile->email = $ifc_param5;
        else
            $data->set($ifc_param5, $superuser, "email");

        //account settings
        if (! $profile)
        {
            //timezone
            $data->set($ifc_param6, $superuser, "timezone");

            //language
            $data->set($ifc_param7, $superuser, "language");
        };

        //background image
        $flag = FALSE;
        if (isset($ifc_param8) || ($flag = (isset($ifc_file1_name) && is_file($ifc_file1))))
        {
            $array = ["jpg", "png", "webp"];

            //delete existing
            foreach ($array AS $extension)
            {
                $file = DESKTOP_PATH . "background." . $extension;
                if (is_file($file)) unlink($file);
            };

            if ($flag)
            {
                $extension = file_extension($ifc_file1_name);
                if (streq($extension, "jpeg")) $extension = "jpg";

                if (in_array($extension, $array))
                    move_uploaded_file($ifc_file1, DESKTOP_PATH . "background." . $extension);
            };
        };

        if ($ifc_response === NULL)
        {
            if ($profile ? $_profile->set($profile) : $data->save())
            {
                header("Location: " . cms_url(["ifc_message" => "__config",
                                               "user"        => DESKTOP_USER]),
                       TRUE, 303);
                exit();
            };

            $ifc_response = t("msg_error");
        };

    case "config":
//..................................................................................................

        //display
        $ifc = new ifc(
            $ifc_response,
            NULL,
            TRUE,
            ["user"   => DESKTOP_USER,
             "object" => $object,
             "parent" => $parent],
             "_config",
            t("settings"));

        //profile
        $profile = nstre(CMS_PROFILE) && cms_load("profile") ?
                   (new profile(TRUE))->get(CMS_PROFILE) : FALSE;

        //account
        $ifc->set(t("account"), "title");

        //disable superuser settings
        $d = $profile ? "d" : "";

        //password
        $ifc->set(t("current_password"),      "password 30 40");
        $ifc->set(t("legacy"),                "checkbox b$d", TRUE, isset($ifc_param2));
        $ifc->set(t("new_password"),          "password 40 40 bg");
        $ifc->set(t("password_confirmation"), "password 40 40 b");

        //email
        $email = $profile ? $profile->email : $data->get("user." . CMS_SUPERUSER, "email");
        $ifc->set(t("email"), "text 40 b", $ifc_param5 ?? $email);

        //timezone
        $array = timezone_identifiers_list();
        $array = array_combine($array, $array);
        $ifc->set(t("time_zone"), "label");
        $ifc->set($array,         "select 40 b$d", $ifc_param6 ?? CMS_TIMEZONE);

        //language
        $array    = ["" => ""] + array_flip(language_ui_available());
        $language = $data->get("user." . CMS_SUPERUSER, "language") ?? "";
        $ifc->set(t("ui_language"), "label");
        $ifc->set($array,           "select 40 b$d", $ifc_param7 ?? $language);

        //desktop
        $ifc->set(t("active_desktop"), "title");

        //background image
        $ifc->set(t("background_image") . " (JPG, PNG, WEBP)", "file 30");
        $ifc->set(t("command_delete") ,                        "checkbox", TRUE);

        $ifc->close();
    };

    //cache selected object and parent permanently
    if (CMS_IFC_MESSAGE !== "")
    {
        cms_cache("desktop." . DESKTOP_USER . ".object", $object, TRUE);
        cms_cache("desktop." . DESKTOP_USER . ".parent", $parent, TRUE);
    };

    //icon
    $desktop_icon =
        ["link"        => "desktop/icon_webpage",
         "note"        => "desktop/icon_note",
         "appointment" => "desktop/icon_appointment",
         "address"     => "desktop/icon_address",
         "container"   => "desktop/icon_container",
         "+container"  => "desktop/icon_containeropen",
         "mailbox"     => "desktop/icon_mailbox",
         "file"        => "desktop/icon_file"];

    //type
    $desktop_type =
        ["link"        => CMS_DESKTOP_TYPE_LINK,
         "note"        => CMS_DESKTOP_TYPE_NOTE,
         "appointment" => CMS_DESKTOP_TYPE_APPOINTMENT,
         "address"     => CMS_DESKTOP_TYPE_ADDRESS,
         "container"   => CMS_DESKTOP_TYPE_CONTAINER,
         "mailbox"     => CMS_DESKTOP_TYPE_MAILBOX,
         "file"        => CMS_DESKTOP_TYPE_FILE];

    //accept
    $desktop_accept =
        ["link"        => CMS_DESKTOP_TYPE_NONE,
         "note"        => CMS_DESKTOP_TYPE_NONE,
         "appointment" => CMS_DESKTOP_TYPE_NONE,
         "address"     => CMS_DESKTOP_TYPE_NONE,
         "container"   => CMS_DESKTOP_TYPE_ALL,
         "mailbox"     => CMS_DESKTOP_TYPE_NONE,
         "file"        => CMS_DESKTOP_TYPE_NONE];

    //popup preopening name
    $_popup = unique_id();

    //menu
    $menu = NULL;
    if ($object) $menu[t("rename") . "|desktop/command_rename"] = "javascript:desktop_rename();";
    $menu[t("command_refresh") . "|desktop/command_refresh"]    = TRUE;
    $menu[t("settings") . "|desktop/command_configuration"]     = "config";

    //display
    $ifc = new ifc(
        $ifc_response,
        NULL,
        $menu,
        ["user"  => DESKTOP_USER,
         "popup" => $_popup],
        NULL,
        NULL,
        "desktop-content");

    //background-image
    $array = ["jpg", "png", "webp"];
    $flag  = FALSE;

    foreach ($array AS $extension)
    {
        $file = DESKTOP_PATH . "background." . $extension;
        if (is_file($file)) { $flag = TRUE; break; };
    };

    if ($flag)
    {
        $url = cms_url(["desktop_display" => "background",
                        "user"            => DESKTOP_USER,
                        "extension"       => $extension,
                        "time"            => filemtime($file)]); //cache buster
        echo("<div id=\"desktop-background\" " .
                  "style=\"--image:url('" . x($url) . "');\">" .
             "</div>");
    };

    //rename object
    if ($object)
    {

?><script>

function desktop_rename()
{
    var value = prompt("<?php echo(q(t("rename")));?>",
                       "<?php echo(q($desktop->object_get($object, "name")));?>");
    if (value) ifc_post("rename", value);
};

</script><?php

    };

    //desktop control
    echo("<div id=\"desktop-control\">" .

         "<a id=\"desktop-logo\" " .
            "href=\"" . x(CMS_HOMEPAGE) . "\" " .
            "title=\"" . x(CMS) . "\" " .
            "onclick=\"window.open(this.href);return false;\">" .
         image(CMS_IFC_EDITION . "/logo") .
         image(CMS_IFC_EDITION . "/icon") .
         "</a>" .

    //desktop control head
         "<div id=\"desktop-control-head\">");

    //interface
    if (cms_permission("interface", NULL, NULL))
        echo("<a href=\"" . x(cms_url(CMS_MODULES_URL . "interface.php")) . "\">" .
             image(CMS_IFC_EDITION . "/icon_interface") . " " . t("backend") .
             "</a>");

    echo("<a href=\"" . x(cms_url(CMS_ROOT_URL . "index.php")) . "\">" .
         image(CMS_IFC_EDITION . "/icon_website") . " " . t("website") .
         "</a>" .
         "</div>" .

    //desktop control body
         "<div id=\"desktop-control-body\">" .

    //user selection
         "<div id=\"desktop-user\">");

    $array = NULL;

    $data->move("first");
    while ($key = $data->move("next"))
    {
        if (! permission_is_user($key)) continue;
        $_key = permission_remove_prefix($key);

        if (
             nstreq($_key, CMS_SUPERUSER)
             &&
             cms_permission(CMS_APPLICATION, NULL, NULL, $_key)
             &&
             cms_permission($_key)
           )
            $array[$data->get($key, "name")] = $_key;
    };

    if ($array)
    {

?><script>

function desktop_user_select(value)
{
    ifc_set("user", value);
    ifc_post();
};

</script><?php

        echo("<select onchange=\"desktop_user_select(this.value);\">" .
             "<option value=\"" . x(CMS_SUPERUSER) . "\"" .
                      (streq(DESKTOP_USER, CMS_SUPERUSER)  ? " selected>" : ">") .
             x(CMS_NAME) .
             "</option>");

        ksort($array, SORT_NATURAL | SORT_FLAG_CASE);
        foreach ($array AS $key => $value)
            echo("<option value=\"" . x($value) . "\"" .
                          (streq(DESKTOP_USER, $value) ? " selected>" : ">") .
                 x($key) .
                 "</option>");

        echo("</select>");
    }
    else
    {
        echo(x(CMS_NAME));
    };

    echo("</div>" .

    //user favourites
         "<div id=\"desktop-link-title\">" .
         ($object ? "<a href=\"javascript:ifc_post('quickaccess');\">" : "") .
         t("favorites") .
         ($object ? " +/-</a>"                                         : "") .
         "</div>" .

         "<div id=\"desktop-link\">");

    $icon        = [];
    $_buffer     = NULL;
    $offset_x    = 10;
    $offset_y    = 42;
    $mod_x       = $offset_x % 105;
    $mod_y       = $offset_y %  60;
    $depth       = $parent ? 0                                  : 1;
    $raster      = $parent ? [$offset_x => [$offset_y => TRUE]] : NULL;
    $path        = NULL;
    $_path       = [];
    $appointment = [];
    $time        = time();
    $time_start  = $time - 3600;
    $time_end    = $time + 3600;

    $desktop->data->move("first");
    while ($key = $desktop->data->move("next"))
    {
        $name = x($desktop->object_get($key, "name"));
        if (streq($key, $object))
            $name = sprintf("<strong>%s</strong>", $name);

        $type = $desktop->object_type($key);

        if ($desktop->object_get($key, "quickaccess"))
            echo("<a href=\"javascript:desktop_activate(" .
                           "'" . qrx($key) . "'," .
                           qrx($desktop_type[$type]) . ");\">" .
                 image($desktop_icon[$type]) . " $name" .
                 "</a>");

        switch ($type)
        {
        default:
//..................................................................................................

            if ($depth == 1)
            {
                $x  = (int)$desktop->object_get($key, "x") - 250;
                if ($x < $offset_x) $x = $offset_x;
                elseif ($x > 1680)  $x = 1680;
                $x -= $x % 105 - $mod_x;

                $y  = (int)$desktop->object_get($key, "y") - 92;
                if ($y < $offset_y) $y = $offset_y;
                elseif ($y > 900)  $y = 900;
                $y -= $y % 60  - $mod_y;

                if (isset($raster[$x][$y]))
                {
                    for (; $x < 1680; $x += 105)
                    {
                        for (; $y < 960; $y += 60)
                        {
                            if (! isset($raster[$x][$y])) break 2;
                        };
                    };
                };

                $raster[$x][$y]  = TRUE;
                $order           = $y * 2000 + $x;
                $color           = $desktop->object_get($key, "color");
                $icon[$order]    = "<div id=\"" . x("dd-$key") . "\" " .
                                        "tabindex=\"0\" " .
                                        "class=\"icon\" " .
                                        "style=\"" . (stre($color) ? "" :
                                                "--color:" . $color . ";") .
                                                "--left:" .  $x . "px;" .
                                                "--top:" .   $y . "px\">" .
                                   image($desktop_icon[$type]) . "<br>$name" .
                                   "</div>";
                $_buffer        .= "dd_register(\"dd-" . q($key) . "\", " .
                                                $desktop_type[$type] . ", " .
                                                $desktop_accept[$type] . ");";
            };

            if (streq($type, "container"))
            {
                if (nstreq($path, $parent))
                {
                    $path = $key;
                    array_push($_path, $path);
                };

                if (
                     ($depth > 0)
                     ||
                     streq($key, $parent)
                   )
                    $depth++;
            };

            break;

        case "/container":
//..................................................................................................

            if (nstreq($path, $parent)) array_pop($_path);
            if ($depth)                 $depth--;
            break;
        };

        if (
             streq($type, "appointment")
             &&
             (($_time = $desktop->object_get($key, "time")) >= $time_start)
           )
            $appointment[$_time] = $key;
    };
    echo("</div>" .

    //create
         "<div id=\"desktop-create-title\">" .
         t("create") .
         "</div>" .

         "<div id=\"desktop-create\">");

?><script>

function desktop_create(type)
{
    var value;

    switch (type)
    {
    case "link":

        value = "<?php echo(q(t("link")));?>";
        break;

    case "note":

        value = "<?php echo(q(t("memo")));?>";
        break;

    case "appointment":

        value = "<?php echo(q(t("appointment")));?>";
        break;

    case "address":

        value = "<?php echo(q(t("contact")));?>";
        break;

    case "container":

        value = "<?php echo(q(t("folder")));?>";
        break;

    case "mailbox":

        value = "<?php echo(q(t("email")));?>";
        break;
    };

    value = prompt("<?php echo(q(t("prompt_create")));?>".replace(/%s/, value), "");

    if (value)
    {
        if (type !== "container")
            load_page("<?php echo(q($_popup));?>",
                      "<?php echo(q(CMS_URL . "blank.htm"));?>");
        ifc_post("create", type + ";" + value);
    };
};

</script><?php

    //link
    echo("<a href=\"javascript:desktop_create('link');\">" .
         image($desktop_icon["link"]) . " " . t("link") .
         "</a>" .

    //note
         "<a href=\"javascript:desktop_create('note');\">" .
         image($desktop_icon["note"]) . " " . t("memo") .
         "</a>" .

    //appointment
         "<a href=\"javascript:desktop_create('appointment');\">" .
         image($desktop_icon["appointment"]) . " " . t("appointment") .
         "</a>" .

    //address
         "<a href=\"javascript:desktop_create('address');\">" .
         image($desktop_icon["address"]) . " " . t("contact") .
         "</a>" .

    //container
         "<a href=\"javascript:desktop_create('container');\">" .
         image($desktop_icon["container"]) . " " . t("folder") .
         "</a>" .

    //mailbox
         "<a href=\"javascript:desktop_create('mailbox');\">" .
         image($desktop_icon["mailbox"]) . " " . t("email") .
         "</a>" .

    //file
         "<a href=\"javascript:desktop_file_select();\">" .
         image($desktop_icon["file"]) . " " . t("file") .
         "</a>" .

         "</div>");

    //show current appointments
    if (! blank($appointment))
    {
        echo("<div id=\"desktop-appointment-title\">" .
             t("upcoming_appointments") .
             "</div>" .

             "<div id=\"desktop-appointment\">");

        $i = 0;
        ksort($appointment, SORT_NUMERIC);

        foreach ($appointment AS $key => $value)
        {
            if (($key < $time_start) || (++$i > 3)) break;

            $name = x($desktop->object_get($value, "name"));

            //lapsed
            if ($key < $time)
                $name = "<span style=\"FONT-STYLE:italic\">" .
                        $name .
                        "</span>";

            //imminent
            elseif ($key <= $time_end)
                $name = "<strong>" .
                        $name .
                        "</strong>";

            echo("<a href=\"javascript:desktop_activate(" .
                           "'" . qrx($value) . "'," .
                           qrx(CMS_DESKTOP_TYPE_APPOINTMENT) . ");\" " .
                    "title=\"" . x(friendly_date($key)) . "\">" .
                 image("desktop/icon_appointment") . " $name" .
                 "</a>");
        };

        echo("</div>");
    };

    //receiver
    echo("<div id=\"dd-receiver\" " .
              "title=\"" . t("copy_to") . "\">" .
         image("desktop/icon_receiver") .
         "</div>" .

    //trashbin
         "<div id=\"dd-trashbin\" " .
              "title=\"" . t("command_delete") . "\">" .
         image("desktop/icon_trashbin") .
         "</div>" .

         "</div>" .

    //desktop control foot
         "<div id=\"desktop-control-foot\">" .

    //logout
         "<a href=\"" . x(CMS_MODULES_URL) . "identification.php?cms_logout=1\">" .
         image(CMS_IFC_EDITION . "/icon_logout") . " " . t("log_out") .
         "</a>" .
         "</div>" .

    //control option
         "<div id=\"desktop-control-option\">" .

    //date / time
         "<div id=\"desktop-date\">" .
         date(t("datetime_format")) .
         "</div>" .

    //color scheme
         "<button id=\"desktop-scheme\" " .
                 "type=\"button\" " .
                 "title=\"" . t("color_scheme") . "\" " .
                 "onclick=\"ifc_scheme_toggle();\" " .
                 "data-agent-info=\"ignore\">" .
         "</button>" .
         "</div>" .

         "</div>" .

    //shortlinks
         "<div id=\"desktop-link-quick\">" .

    //instant messenger
         "<a href=\"javascript:load_page('','" .
             qrx(cms_url(["desktop_display"   => "interface",
                          "desktop_interface" => "ims",
                          "user"              => DESKTOP_USER])) . "');\" " .
            "title=\"" . t("messenger") . "\">" .
         (is_file(DESKTOP_PATH . "ims.flag") ?
         "<span class=\"blink\">" .
         image("desktop/icon_ims") .
         "</span>" .
         "</a> " .
         "<audio autoplay>" .
         "<source src=\"" . CMS_SOUNDS_URL . "desktop/ims_alert.mp3\" " .
                 "type=\"audio/mpeg\">" .
         "</audio>" :
         image("desktop/icon_ims") .
         "</a>") .

    //calendar
         "<a href=\"javascript:load_page('','" .
             qrx(cms_url(["desktop_display"   => "interface",
                          "desktop_interface" => "appointment",
                          "user"              => DESKTOP_USER])) . "');\" " .
            "title=\"" . t("calendar") . "\">" .
         image("desktop/icon_appointment") .
         "</a>" .

    //address book
         "<a href=\"javascript:load_page('','" .
             qrx(cms_url(["desktop_display"   => "interface",
                          "desktop_interface" => "address",
                          "user"              => DESKTOP_USER])) . "');\" " .
            "title=\"" . t("contacts") . "\">" .
         image("desktop/icon_address") .
         "</a>" .
         "</div>");

    //path
    if (count($_path))
    {
        echo("<div id=\"desktop-path\">" .
             "<a href=\"javascript:ifc_post('activate');\">" .
             t("home") .
             "</a>");

        foreach ($_path AS $key => $value)
        {
            echo(" / <a href=\"javascript:desktop_activate('" . qrx($value) . "');\">" .
                 x($desktop->object_get($value, "name")) .
                 "</a>");
        };

        echo("</div>");
    };

    if ($parent)
    {
        $_parent = $desktop->data->move("parent", $parent);

        echo("<div id=\"dd-" . x($_parent) . "\" " .
                  "class=\"icon\" " .
                  "tabindex=\"0\" " .
                  "style=\"--left:" . $offset_x . "px;" .
                          "--top:" . $offset_y . "px\">" .
             image("desktop/icon_containeropen") . "<br>" .
             ($_parent ? x($desktop->object_get($_parent, "name")) : t("home")) .
             "</div>");
    };

    //sort by tab order
    ksort($icon);
    echo(implode("", $icon));

    //file upload
    echo("<div id=\"desktop-file\">" .
         "<span>" . t("drop_to_upload") . "</span>" .
         "<input type=\"file\" " .
                "name=\"ifc_file1[]\" " .
                "multiple>" .
         "</div>");

    //upload limit
    $limit = get_upload_limit();

?><script>

//file drop
(() =>
{
    const overlay = document.getElementById("desktop-file");
    const input   = overlay.querySelector("INPUT");
    const limit   = <?php echo($limit);?>;
    const is_file = (e) => e.dataTransfer && e.dataTransfer.types.includes("Files");
    const upload  = (list, x = "", y = "") =>
    {
        if (! list.length) return;

        //check size limit
        const size = Array.from(list).reduce((total, file) => total + file.size, 0);
        if (limit && (size > limit))
        {
            input.value = "";
            ifc_response("<?php echo(q(t("msg_error") . sprintf(t("err_upload_limit"), format_bytesize($limit))));?>");
            return;
        };

        input.files = list;
        ifc_post("upload", x + "," + y);
    };

    window.desktop_file_select = () => input.click();

    fx_event_listen(input, "change", () =>
    {
        upload(input.files);
    });

    fx_event_listen(document, "dragenter", (e) =>
    {
        if (! is_file(e)) return;

        e.preventDefault();
        overlay.classList.add("active");
    }, false);

    fx_event_listen(document, "dragover", (e) =>
    {
        if (is_file(e)) e.preventDefault();
    }, false);

    fx_event_listen(overlay, "dragleave", () =>
    {
        overlay.classList.remove("active");
    });

    fx_event_listen(document, "drop", (e) =>
    {
        if (! is_file(e)) return;

        e.preventDefault();
        overlay.classList.remove("active");

        upload(e.dataTransfer.files, e.clientX + fx_window_left, e.clientY + fx_window_top);
    }, false);
})();

function desktop_event(event,
                       source,
                       target)
{
    source_id = (source == null) ? "" : source.id.substring(3);
    target_id = (target == null) ? "" : target.id.substring(3);

    switch (event)
    {
    case "activate":

        if (source_id == "trashbin") break;
        if (source_id == "receiver") break;

        desktop_activate(source_id, source.dd_type);
        break;

    case "select":

        if (source_id == "")         break;
        if (source_id == "trashbin") break;
        if (source_id == "receiver") break;
        ifc_post("select", source_id);
        break;

    case "dropon":

        switch (target_id)
        {
        case "trashbin":

            if (confirm("<?php echo(q(t("command_delete")));?>: " +
                        "\"" + source.textContent + "\"?"))
                ifc_post("delete", source_id);
            break;

        case "receiver":

            ifc_post("send", source_id);
            break;

        default:

            ifc_post("move", source_id + "," + target_id);
        };

        break;

    case "drop":

        ifc_post("drop", source_id + "," + fx_mouse_x + "," + fx_mouse_y);
        break;
    };
};

function desktop_activate(id,
                          type = 0)
{
    //preopen popup
    switch (type)
    {
    case "<?php echo(q(CMS_DESKTOP_TYPE_LINK));?>":
    case "<?php echo(q(CMS_DESKTOP_TYPE_NOTE));?>":
    case "<?php echo(q(CMS_DESKTOP_TYPE_APPOINTMENT));?>":
    case "<?php echo(q(CMS_DESKTOP_TYPE_ADDRESS));?>":
    case "<?php echo(q(CMS_DESKTOP_TYPE_MAILBOX));?>":
        load_page("<?php echo(q($_popup));?>",
                  "<?php echo(q(CMS_URL . "blank.htm"));?>");
    };

    ifc_post("activate", id);
};

//keyboard control
fx_event_listen(document.documentElement, "keydown", (e) =>
{
    if (e.repeat || ! e.target.matches("DIV.icon")) return;

    const trashbin = document.getElementById("dd-trashbin");

    switch (e.key)
    {
    case "Enter":

        desktop_event("activate", e.target, null);
        break;

    case " ":

        desktop_event("select", e.target, null);
        break;

    case "Delete":

        if (e.target.dd_fixed) return;
        desktop_event("dropon", e.target, trashbin);
        break;

    default:

        return;
    };

    e.preventDefault();
}, false);

//initial focus
fx_event_listen("window_load", () =>
{
    (document.querySelector("DIV.icon:has(STRONG)") ?? document.querySelector("DIV.icon"))?.focus({ preventScroll: true });
});

dd_set_callback(desktop_event);
dd_register("dd-receiver", 0, 255, true);
dd_register("dd-trashbin", 0, 255, true);

<?php

    if ($parent)
        echo("dd_register(\"dd-" . q($_parent) . "\", " .
                          $desktop_type["container"] . ", " .
                          $desktop_accept["container"] . ", " .
                          "true);");
    echo($_buffer);

?>

</script><?php

    //open popup
    if ($load)
        echo(jscript("load_page('" . q($popup) . "','" .
                     q(cms_url(["desktop_display" => "interface",
                                "user"            => DESKTOP_USER,
                                "object"          => $object])) . "');"));

    //download file
    if ($download)
        echo(jscript("fx_event_listen('window_load', () => ifc_download('" .
                     q(cms_url(["desktop_display" => "download",
                                "user"            => DESKTOP_USER,
                                "object"          => $object])) . "'));"));

    $ifc->close();

case "interface":
//..................................................................................................

    $desktop = new desktop(DESKTOP_USER);

    if (empty($object))
    {
        if (blank($desktop_interface)) ifc_close_external();
        $object = 0;
    }
    else
    {
        $desktop_interface = $desktop->object_type($object);
    };

    $file = CMS_DESKTOP_PATH . "desktop.$desktop_interface.inc";
    if (! is_file($file)) ifc_close_external();

    $param = ["desktop_interface" => $desktop_interface,
              "user"              => DESKTOP_USER,
              "object"            => $object];

    require($file);
    exit();

case "download":
//..................................................................................................

    $desktop = new desktop(DESKTOP_USER);

    //check file
    init($object);
    if (
         streq($desktop->object_type($object), "file")
         &&
         is_file($file = $desktop->file_path($object))
       )
    {
        download($file, file_name($desktop->object_get($object, "name")));
        exit();
    };

    http_response_code(404); //not found
    exit();

case "background":
//..................................................................................................

    while (preg_match("/^(?:jpg|png|webp)$/", $extension ?? ""))
    {
        //check file
        $file = DESKTOP_PATH . "background." . $extension;
        if (! is_file($file)) break;

        //send headers
        header("Cache-Control: private, max-age=86400");
        header("Content-Type: " . get_mime_type($file));

        //send file
        readfile($file);
        exit();
    };

    http_response_code(404); //not found
    exit();
};