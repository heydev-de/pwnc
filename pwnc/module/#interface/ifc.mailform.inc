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

//load libraries
if (! cms_load("flexview")) ifc_inactive($ifc_page);

//permission
define("CMS_MAILFORM_PERMISSION_OPERATOR", "operator");
ifc_permission([""                                     => t("access"),
                "." . CMS_MAILFORM_PERMISSION_OPERATOR => t("operator")]);

cms_cache_init($object, "mailform." . CMS_USER . ".object", "");

//==================================================================================================
//   MESSAGE HANDLING / SUB DISPLAY
//==================================================================================================

switch (CMS_IFC_MESSAGE)
{
case "select":
//..................................................................................................

    $object = $ifc_param;
    break;

case "display":
//..................................................................................................

    if ($object && cms_load("template"))
        template_preview(
            "<?php\n" .
            "\$GLOBALS[\"mailform_form\"] = " . var_export($object, TRUE) . ";\n" .
            "cms_application(\"mailform\");\n" .
            "?>",
            FALSE, NULL, FALSE);
    exit();

case "add_receiver":
case "add_element":
//..................................................................................................

    $ifc_param = $object; //target

    switch (CMS_IFC_MESSAGE)
    {
    case "add_receiver":

        $ifc_param1 = t("new_form"); //name
        break;

    case "add_element":

        $ifc_param1 = t("new_element"); //name
        $ifc_param2 = "text";           //subtype
        break;
    };

case "add_receiver_target":
case "add_element_target":
//..................................................................................................

    $data     = new data("#system/mailform");
    $flexview = new flexview();

    $flexview->import_data($data);

    //display
    $ifc = new ifc($ifc_response,
                   $ifc_page,
                   [t("command_cancel") . "|mailform/command_cancel" => FALSE],
                   ["object" => $object],
                   NULL,
                   streq(substr(CMS_IFC_MESSAGE, 0, 13), "add_receiver") ?
                   t("create_form") : t("create_element"));

    ifc_table_open();
    echo("<colgroup>" .
         "<col style=\"WIDTH:0\">" .
         "<col>" .
         "</colgroup>" .

         "<tr>" .

    //data
         "<th>" .
         t("step_1_settings") .
         "</th>" .

    //target
         "<th>" .
         t("step_2_position") .
         "</th>" .
         "</tr>" .
         "<tr>" .

    //data
         "<td>");

    switch (CMS_IFC_MESSAGE)
    {
    case "add_receiver":
    case "add_receiver_target":

        //name
        $ifc->set(t("name"), "text 50 256 l", $ifc_param1);
        break;

    case "add_element":
    case "add_element_target":

        //name
        $ifc->set(t("name"), "text 50 256 bl", $ifc_param1);

        //type
        $ifc->set(t("type"), "label");
        $ifc->set([t("options") . "|mailform/icon_checkbox"     => "checkbox",
                   t("choice") . "|mailform/icon_radio"         => "radio",
                   t("choice_list") . "|mailform/icon_select"   => "select",
                   t("text_line") . "|mailform/icon_text"       => "text",
                   t("text_area") . "|mailform/icon_textarea"   => "textarea",
                   t("html_code") . "|mailform/icon_code"       => "code",
                   t("hidden_field") . "|mailform/icon_hidden"  => "hidden",
                   t("attachment") . "|mailform/icon_file"      => "file",
                   t("page_break") . "|mailform/icon_pagebreak" => "pagebreak"],
                  "select 50",
                  $ifc_param2);
        break;
    };

    echo("</td>" .

    //target
         "<td class=\"target\">");

    $flexview->set_encoding_function(__NAMESPACE__ . "\\qr");

    switch (CMS_IFC_MESSAGE)
    {
    case "add_receiver":
    case "add_receiver_target":

        $flexview->show_target(
            $ifc_param,
            "javascript:ifc_post('add_receiver_target','%index%');",
            "javascript:ifc_post('add_receiver_insert','%index%');",
            "javascript:ifc_post('add_receiver_append','%index%');",
            "name",
            0,
            TRUE,                 //insert type list
            NULL,                 //insert subtype list
            ["base"      => TRUE, //append type list
             "container" => TRUE]);
        break;

    case "add_element":
    case "add_element_target":

        $flexview->show_target(
            $ifc_param,
            "javascript:ifc_post('add_element_target','%index%');",
            "javascript:ifc_post('add_element_insert','%index%');",
            "javascript:ifc_post('add_element_append','%index%');",
            "name",
            0,
            ["container" => TRUE], //insert type list
            NULL,                  //insert subtype list
            ["checkbox"  => TRUE,  //append type list
             "radio"     => TRUE,
             "select"    => TRUE,
             "text"      => TRUE,
             "textarea"  => TRUE,
             "code"      => TRUE,
             "hidden"    => TRUE,
             "file"      => TRUE,
             "pagebreak" => TRUE]);
        break;
    };

    echo("</td>" .
         "</tr>");
    ifc_table_close();

    $ifc->close();

case "add_receiver_insert":
case "add_receiver_append":
//..................................................................................................

    //set name if none is given
    if (! language_get($ifc_param1, FALSE))
        $ifc_param1 = language_set($ifc_param1, t("new_form"), FALSE);

    $data = new data("#system/mailform");
    $data->set_buffer(
        [["name"  => $ifc_param1,
          "#type" => "container"],
         ["#type" => "/container"]]);

    switch (CMS_IFC_MESSAGE)
    {
    case "add_receiver_insert":

        $_object = $data->insert($ifc_param);
        break;

    case "add_receiver_append":

        $_object = $data->append($ifc_param);
        break;
    };

    //create template
    if (cms_load("template"))
    {
        $template           = new template();
        $template->operator = TRUE;
        $template_index     = $template->add(
            language_get($ifc_param1, FALSE), //name
            NULL,                             //category
            NULL,                             //page
            "<CMS:nocache>" .                 //code
            "<?php\n" .
            "\$GLOBALS[\"mailform_form\"] = \"$_object\";\n" .
            "cms_application(\"mailform\");\n" .
            "?>" .
            "</CMS:nocache>");

        if ($template_index !== FALSE)
            $data->set($template_index, $_object, "template");
    };

    if ($data->save())
    {
        $object       = $_object;
        $ifc_response = t("msg_done");
        break;
    };

    if (! blank($template_index)) $template->delete($template_index);
    $ifc_response = t("msg_error");
    break;

case "add_element_insert":
case "add_element_append":
//..................................................................................................

    //set name in default language if not given
    if (! language_get($ifc_param1, FALSE))
        $ifc_param1 = language_set($ifc_param1, t("new_element"), FALSE);

    //set default values
    switch ($ifc_param2)
    {
    case "code":

        $code = "<input id=\"%id%\"\n" .
                "       name=\"%name%\"\n" .
                "       type=\"text\"\n" .
                "       value=\"%value%\"\n" .
                "       placeholder=\"%label%\">";
        break;

    default:

        $code = NULL;
        break;
    };

    $data = new data("#system/mailform");
    $data->set_buffer(
        [["name"  => $ifc_param1,
          "#type" => $ifc_param2,
          "code"  => $code]]);

    switch (CMS_IFC_MESSAGE)
    {
    case "add_element_insert":

        $_object = $data->insert($ifc_param);
        break;

    case "add_element_append":

        $_object = $data->append($ifc_param);
        break;
    };

    if ($data->save())
    {
        $object       = $_object;
        $ifc_response = t("msg_done");
        break;
    };

    $ifc_response = t("msg_error");
    break;

case "save":
//..................................................................................................

    //set name in default language if not given
    if (! language_get($ifc_param1, FALSE))
        $ifc_param1 = language_set($ifc_param1, t("unknown"), FALSE);

    $data = new data("#system/mailform");
    $type = $data->get($object, "#type");

    $data->set($ifc_param1, $object, "name");

    switch ($type)
    {
    case "container":
//..................................................................................................

        $data->set($ifc_param2,        $object, "description");
        $data->set($ifc_param3,        $object, "email");
        $data->set($ifc_param4,        $object, "url");
        $data->set($ifc_param5,        $object, "confirmation");
        $data->set($ifc_param6,        $object, "submit");
        $data->set(isset($ifc_param7), $object, "captcha");

        //update template
        if (
             ($template_index = $data->get($object, "template"))
             &&
             cms_load("template")
           )
        {
            $template           = new template();
            $template->operator = TRUE;

            if ($array = $template->get($template_index))
                $template->set($template_index,                  //index
                               language_get($ifc_param1, FALSE), //name
                               $array["category"] ?? NULL,       //category
                               $array["page"]     ?? NULL);      //page
        };

        break;

    case "checkbox":
    case "radio":
//..................................................................................................

        $data->set($ifc_param2,         $object, "id");
        $data->set($ifc_param3,         $object, "description");
        $data->set($ifc_param4,         $object, "option");
        $data->set($ifc_param5,         $object, "column");
        $data->set(isset($ifc_param6),  $object, "required");
        $data->set(isset($ifc_param7),  $object, "secret");
        break;

    case "select":
//..................................................................................................

        $data->set($ifc_param2,         $object, "id");
        $data->set($ifc_param3,         $object, "description");
        $data->set($ifc_param4,         $object, "option");
        $data->set(isset($ifc_param5),  $object, "required");
        $data->set(isset($ifc_param6),  $object, "secret");
        break;

    case "text":
//..................................................................................................

        $data->set($ifc_param2,         $object, "id");
        $data->set($ifc_param3,         $object, "description");
        $data->set((int)$ifc_param4,    $object, "width");
        $data->set((int)$ifc_param5,    $object, "length");
        $data->set($ifc_param6,         $object, "default");
        $data->set(nstre($ifc_param9) ? $ifc_param9 : $ifc_param7,
                   $object,
                   "match");
        $data->set(isset($ifc_param8),  $object, "required");
        $data->set(isset($ifc_param10), $object, "confirm");
        $data->set(isset($ifc_param11), $object, "secret");
        break;

    case "textarea":
//..................................................................................................

        $data->set($ifc_param2,         $object, "id");
        $data->set($ifc_param3,         $object, "description");
        $data->set((int)$ifc_param4,    $object, "width");
        $data->set((int)$ifc_param5,    $object, "height");
        $data->set($ifc_param6,         $object, "default");
        $data->set(isset($ifc_param7),  $object, "required");
        $data->set(isset($ifc_param8),  $object, "secret");
        break;

    case "code":
//..................................................................................................

        $data->set($ifc_param2,         $object, "id");
        $data->set($ifc_param3,         $object, "description");
        $data->set($ifc_param4,         $object, "code");
        $data->set(isset($ifc_param5),  $object, "codeonly");
        $data->set($ifc_param6,         $object, "default");
        $data->set(blank($ifc_param9) ? $ifc_param7 : $ifc_param9,
                   $object,
                   "match");
        $data->set(isset($ifc_param8),  $object, "required");
        $data->set(isset($ifc_param10), $object, "secret");
        break;

    case "file":
//..................................................................................................

        $data->set($ifc_param2,         $object, "id");
        $data->set($ifc_param3,         $object, "description");
        $data->set((int)$ifc_param4,    $object, "size");
        $data->set(isset($ifc_param5),  $object, "multiple");
        $data->set(isset($ifc_param6),  $object, "required");
        $data->set(isset($ifc_param7),  $object, "secret");
        break;

    case "hidden":
//..................................................................................................

        $data->set($ifc_param2,         $object, "id");
        $data->set($ifc_param3,         $object, "default");
        $data->set(isset($ifc_param4),  $object, "confirm");
        $data->set(isset($ifc_param5),  $object, "secret");
        break;
    };

    if ($data->save())
    {
        $ifc_response = t("msg_done");
        break;
    };

    $ifc_response = t("msg_error");
    break;

case "copy_insert":
case "copy_append":
case "cut_insert":
case "cut_append":
//..................................................................................................

    $data      = new data("#system/mailform");
    $_data     = clone $data; //use clone of data structure as source
    $store     = $data->data;
    $ifc_param = explode(",", $ifc_param);
    $value     = $ifc_param[0];
    $ifc_param = $ifc_param[1];

    //load template extension
    if ($flag_template = cms_load("template"))
    {
        $template           = new template();
        $template->operator = TRUE;
    };

    $source_is_container = $data->is_container($value);
    $target_is_container = $data->is_container($ifc_param);
    $flag_copy           = FALSE;

    //copy / cut
    switch (CMS_IFC_MESSAGE)
    {
    case "copy_insert":

        //containers may not be inserted
        if ($source_is_container) break 2;

    case "copy_append":

        //containers may only be appended to containers
        if ($source_is_container && ! $target_is_container) break 2;

        //buffer section in clone
        $_data->copy($value);
        $flag_copy = TRUE;
        break;

    case "cut_insert":

        //containers may not be inserted
        if ($source_is_container) break 2;

    case "cut_append":

        //containers may only be appended to containers
        if ($source_is_container && ! $target_is_container) break 2;

        //target is contained in source
        if ($data->is_child($ifc_param, $value))
        {
            //buffer section in clone
            $_data->copy($value);
            $flag_copy = TRUE;
        }
        else
        {
            //remove section in master
            $data->del($value);

            //buffer section in clone
            $_data->cut($value);
        };
        break;
    };

    //transmit buffer from clone to master
    $data->buffer = $_data->buffer;

    //paste
    switch (CMS_IFC_MESSAGE)
    {
    case "copy_insert":
    case "cut_insert":

        //insert buffer in master
        $_object = $data->insert($ifc_param);
        break;

    case "copy_append":
    case "cut_append":

        //append buffer in master
        $_object = $data->append($ifc_param);
        break;
    };

    //create template on copy
    if (
         $source_is_container
         &&
         $flag_template
         &&
         $flag_copy
       )
    {
        $template_index = $template->add(
            $data->get($_object, "name"), //name
            NULL,                         //category
            NULL,                         //base
            "<CMS:nocache>" .             //code
            "<?php\n" .
            "\$GLOBALS[\"mailform_form\"] = \"$_object\";\n" .
            "cms_application(\"mailform\");\n" .
            "?>" .
            "</CMS:nocache>");

        if ($template_index !== FALSE)
            $data->set($template_index, $_object, "template");
    };

    //save changes
    if (($_object !== FALSE) && $data->save())
    {
        //set target as selection
        switch (CMS_IFC_MESSAGE)
        {
        case "copy_insert":
        case "cut_insert":

            $object = $ifc_param;
            break;

        case "copy_append":
        case "cut_append":

            $object = $data->move("parent", $ifc_param);
            break;
        };

        $ifc_response = t("msg_done");
        break;
    };

    //restore on error
    $data->data = $store;

    //remove template created on copy
    if (! blank($template_index)) $template->delete($template_index);

    $ifc_response = t("msg_error");
    break;

case "del":
//..................................................................................................

    $data    = new data("#system/mailform");
    $stack   = [];
    $_object = $object;

    //get path to object
    while ($_object = $data->move("parent", $_object))
        array_unshift($stack, $_object);
    array_unshift($stack, 0);

    //delete
    $template = $data->get($ifc_param, "template");
    $data->del($ifc_param);

    if ($data->save())
    {
        //select last existing object in path
        while (! $data->get($object))
        {
            $object = array_pop($stack);
            if ($object === 0) break;
        };

        //delete templates
        if ($template && cms_load("template"))
        {
            $_template           = new template();
            $_template->operator = TRUE;
            $_template->delete($template);
        };

        $ifc_response = t("msg_done");
        break;
    };

    $ifc_response = t("msg_error");
    break;

case "config":
//..................................................................................................

    if (! cms_permission(CMS_MAILFORM_PERMISSION_OPERATOR)) break; //no permission

    //get values
    if (streq(CMS_IFC_MESSAGE, "config"))
    {
        $system     = new system();
        $ifc_param1 = $system->getval("email", "address");
        $ifc_param2 = $system->getval("email", "reply_to");
        $ifc_param3 = $system->getval("email", "test");
        $ifc_param4 = $system->getval("email", "method");
        $ifc_param5 = $system->getval("email", "smtp");
        $ifc_param6 = $system->getval("email", "username");
        $ifc_param7 = $system->getval("email", "password");
    };

    //display
    $ifc = new ifc($ifc_response,
                   $ifc_page,
                   TRUE,
                   ["object" => $object],
                   "_config",
                   t("set_up_connection"));

    $ifc->set(t("email_from"),        "text 40 b", $ifc_param1 ? $ifc_param1 : CMS_EMAIL_AGENT);
    $ifc->set(t("email_reply_to"),    "text 40 b", $ifc_param2);
    $ifc->set(t("email_test"),        "text 40 b", $ifc_param3);
    $ifc->set(t("use_mail_function"), "radio b",   "mail", streq($ifc_param4, "mail"));
    $ifc->set(t("smtp_settings"),     "title");
    $ifc->set(t("use_smtp_server"),   "radio b",     NULL, stre($ifc_param4));
    $ifc->set(t("smtp_server"),       "text 40 b",   $ifc_param5);
    $ifc->set(t("user"),              "text 40 b",   $ifc_param6);
    $ifc->set(t("password"),          "password 40", $ifc_param7);

    $ifc->close();

case "_config":
//..................................................................................................

    if (! cms_permission(CMS_MAILFORM_PERMISSION_OPERATOR)) break; //no permission

    //set values
    $system = new system();
    $system->setval($ifc_param1, "email", "address");
    $system->setval($ifc_param2, "email", "reply_to");
    $system->setval($ifc_param3, "email", "test");
    $system->setval($ifc_param4, "email", "method");
    $system->setval($ifc_param5, "email", "smtp");
    $system->setval($ifc_param6, "email", "username");
    $system->setval($ifc_param7, "email", "password");

    $ifc_response = $system->save() ? t("msg_done") : t("msg_error");
    break;

case "test":
//..................................................................................................

    if (! cms_permission(CMS_MAILFORM_PERMISSION_OPERATOR)) break; //no permission

    $ifc_response = t("msg_error");

    if (! cms_load("smtp")) break;

    $smtp = new smtp();

    if (! $smtp->enabled)
    {
        $ifc_response = t("msg_error") . x($smtp->response);
    }

    elseif (cms_load("mime"))
    {
        //generate test message
        $mime = new mime();
        $mime->add_text(t("test_mail_subject"), //subject
                        t("test_mail_body"));   //body

        //get receiver
        $system   = new system();
        $reply_to = $system->getval("email", "reply_to");
        $to       = $system->getval("email", "test") ?? (nstre($reply_to) ? $reply_to : CMS_EMAIL_AGENT);

        //send test message
        $ifc_response =
            $smtp->send(
                $mime,           //mime
                CMS_EMAIL_AGENT, //from
                $to,             //to
                NULL,            //cc
                NULL,            //bcc
                $reply_to) ?     //reply_to
            t("msg_done") :
            t("msg_error") . x($smtp->response);

        $smtp->quit();
    };

    break;
};

//==================================================================================================
//   MAIN DISPLAY
//==================================================================================================

//cache selected object permanently
if (CMS_IFC_MESSAGE !== "") cms_cache("mailform." . CMS_USER . ".object", $object, TRUE);

$data           = new data("#system/mailform");
$type           = $data->get($object, "#type");
$flag_pagebreak = nstreq($type, "pagebreak");
$flexview       = new flexview();

$flexview->import_data($data);

//menu
$menu = [t("create_form") . "|mailform/command_add_form"       => "add_receiver",
         t("create_element") . "|mailform/command_add_element" => "add_element"];
if (cms_permission(CMS_MAILFORM_PERMISSION_OPERATOR))
{
    $menu[t("set_up_connection") . "|mailform/command_configuration"] = "config";
    $menu[t("send_test_mail") . "|mailform/command_test"]             = "test";
};

//display
$ifc = new ifc($ifc_response,
               $ifc_page,
               $menu,
               ["object" => $object]);

echo("<table class=\"layout\">" .

     "<colgroup>" .
     "<col>" .
     (($object && $flag_pagebreak) ? "<col style=\"WIDTH:0\">" : "") .
     "</colgroup>" .

     "<tr>" .
     "<td>");

ifc_table_open();

//header
echo("<tr>" .
     "<th>" .
     t("ifc_mailform") .
     "</th>" .
     "</tr>" .

//folder
     "<tr>" .
     "<td>");

?><script>

function mailform_flexview_event(event,
                                 source,
                                 target)
{
    var source_id = "";
    var target_id = "";
    var action    = "";

    if (source !== null)
        source_id = source.getAttribute("data-fv-hir-index");

    if (target !== null)
    {
        target_id = target.getAttribute("data-fv-hir-index");
        action    = target.classList.contains("fv-hir-source") ? "insert" : "append";
    };

    switch (event)
    {
    case "dropon":

        if (target.id === "trashbin")     ifc_post("del", source_id);
        else if (source_id !== target_id) ifc_post("cut_" + action, source_id + "," + target_id);
        break;

    case "dropon_alt":

        ifc_post("copy_" + action, source_id + "," + target_id);
        break;
    };
};

</script><?php

$flexview->set_encoding_function(__NAMESPACE__ . "\\qr");
$flexview->show_hierarchy(
    $object,
    "javascript:ifc_post('select','%index%');",
    "name",
    NULL,
    ["container" => "mailform/icon_form",
     "checkbox"  => "mailform/icon_checkbox",
     "radio"     => "mailform/icon_radio",
     "select"    => "mailform/icon_select",
     "text"      => "mailform/icon_text",
     "textarea"  => "mailform/icon_textarea",
     "code"      => "mailform/icon_code",
     "hidden"    => "mailform/icon_hidden",
     "file"      => "mailform/icon_file",
     "pagebreak" => "mailform/icon_pagebreak"],
    "",
    "mailform_flexview_event",
    ["#none"     => ["index"  =>    1, "insert" =>    0, "append" =>    0],
     "base"      => ["index"  =>    2, "insert" =>    4, "append" =>    4],
     "container" => ["index"  =>    4, "insert" => 4088, "append" =>    4],
     "checkbox"  => ["index"  =>    8, "insert" =>    0, "append" => 4088],
     "radio"     => ["index"  =>   16, "insert" =>    0, "append" => 4088],
     "select"    => ["index"  =>   32, "insert" =>    0, "append" => 4088],
     "text"      => ["index"  =>   64, "insert" =>    0, "append" => 4088],
     "textarea"  => ["index"  =>  128, "insert" =>    0, "append" => 4088],
     "code"      => ["index"  =>  256, "insert" =>    0, "append" => 4088],
     "hidden"    => ["index"  =>  512, "insert" =>    0, "append" => 4088],
     "file"      => ["index"  => 1024, "insert" =>    0, "append" => 4088],
     "pagebreak" => ["index"  => 2048, "insert" =>    0, "append" => 4088]]);

echo("</td>" .
     "</tr>" .

//trash bin
     "<tr>" .
     "<td id=\"trashbin\" " .
         "title=\"" . t("drag_here_to_delete") . "\" " .
         "class=\"varied\">" .
     image("mailform/command_delete") . " " . t("command_delete") .
     jscript("dd_register(document.getElementById(\"trashbin\"), 0, 4093, true);") .
     "</td>" .
     "</tr>");
ifc_table_close();

echo("</td>");

//data
if ($object && $flag_pagebreak)
{
    //data
    echo("<td>");

    ifc_table_open();
    echo("<tr>" .
         "<th>");

    //field type
    $array = ["checkbox"  => t("options"),
              "radio"     => t("choice"),
              "select"    => t("choice_list"),
              "text"      => t("text_line"),
              "textarea"  => t("text_area"),
              "code"      => t("html_code"),
              "hidden"    => t("hidden_field"),
              "file"      => t("attachment"),
              "pagebreak" => t("page_break")];
    echo(($array[$type ?? ""] ?? t("settings")) .

         "</th>" .
         "</tr>" .
         "<tr>" .
         "<td>");

    //get active form object
    $_object = $object;

    while (! $data->is_container($_object))
    {
        $_object = $data->move("parent", $_object);
        if (! $_object) break;
    };

    //name
    $ifc->set(t("name"), "text 50 256 bl", $data->get($object, "name"));

    echo("<div style=\"TEXT-ALIGN:right\">");

    //get active form object
    $_object = $object;

    while (! $data->is_container($_object))
    {
        $_object = $data->move("parent", $_object);
        if (! $_object) break;
    };

    //display button
    if ($_object)
        $ifc->set(t("command_show"),
                  "button",
                  "javascript:load_page('" .
                  q(cms_url(["ifc_page"    => CMS_IFC_PAGE,
                             "ifc_message" => "display",
                             "ifc_option"  => "external",
                             "object"      => $_object])) . "');");

    //save button
    $ifc->set(t("command_save"), "button", "save");
    echo("</div>");

    //field id
    if (nstreq($type, "container"))
        $ifc->set(t("field_id"), "text 50 256 b", $data->get($object, "id"));

    switch ($type)
    {
    case "container":
//..................................................................................................

        //description
        $ifc->set(t("description"), "texteditor 50x8 bilrt", $data->get($object, "description"));

        //receiver address
        $ifc->set(t("recipient_email"), "text 50 256 bl", $data->get($object, "email"));

        //target address
        $ifc->set(t("target_url_http_post"), "text 50 256 bl", $data->get($object, "url"));

        //confirmation text
        $ifc->set(t("hint_field_id_transmission"), "info b");
        $ifc->set(t("confirmation_text"),          "texteditor 50x8 bilrt", $data->get($object, "confirmation"));

        //submit button
        $ifc->set(t("submit_button_labeling"), "text 50 256 bl", $data->get($object, "submit"));

        //captcha
        $ifc->set(t("use_captcha"), "checkbox b", TRUE, $data->get($object, "captcha"));
        break;

    case "checkbox":
    case "radio":
//..................................................................................................

        //description
        $ifc->set(t("description"), "texteditor 50x8 bilrt", $data->get($object, "description"));

        //option list
        $ifc->set(t("options"),               "textarea 50x16 bl", $data->get($object, "option"));
        $ifc->set(t("hint_preselect_option"), "info b");
        $ifc->set(t("columns"),               "label");
        $ifc->set([1 => 1,
                   2 => 2,
                   3 => 3,
                   4 => 4],
                  "select :",
                  $data->get($object, "column"));

        //required flag
        $ifc->set(t("input_required"), "checkbox b", TRUE, $data->get($object, "required"));

        //do not send data in confirmation flag
        $ifc->set(t("hide_in_confirmation"), "checkbox", TRUE, $data->get($object, "secret"));
        break;

    case "select":
//..................................................................................................

        //description
        $ifc->set(t("description"), "texteditor 50x8 bilrt", $data->get($object, "description"));

        //option list
        $ifc->set(t("options"),               "textarea 50x16 bl", $data->get($object, "option"));
        $ifc->set(t("hint_preselect_option"), "info b");

        //required flag
        $ifc->set(t("input_required"), "checkbox b", TRUE, $data->get($object, "required"));

        //do not send data in confirmation flag
        $ifc->set(t("hide_in_confirmation"), "checkbox", TRUE, $data->get($object, "secret"));
        break;

    case "text":
//..................................................................................................

        //description
        $ifc->set(t("description"), "texteditor 50x8 bilrt", $data->get($object, "description"));

        //field width in characters
        $ifc->set(t("width"), "text 3 3 :", $data->get($object, "width"));

        //maximum text length
        $ifc->set(t("characters"), "text 3 3 :b", $data->get($object, "length"));

        //default value
        $ifc->set(t("default"), "text 50 256 bl", $data->get($object, "default"));

        //prefab verifications
        $array = [" "            => "",
                  t("name")      => "/^[\p{L}\p{P}\p{Zs}]*$/u",                   //name
                  t("street_no") => "/^[\p{L}\p{P}\p{Zs}\p{Nd}]*$/u",             //street
                  t("phone_fax") => "/^[ \/\(\)0-9\+\-]*$/",                      //phone
                  t("email")     => "/^.+@.+\..+$/",                              //email
                  t("url")       => "/^(?:[!#$&-;=?-[\]_a-z~]|%[0-9a-f]{2})*$/i", //url
                  t("number")    => "/^\p{Nd}*$/u"];                              //number
        $match = $data->get($object, "match");
        $flag  = in_array($match, $array);

        $ifc->set(t("input_validation"), "label");
        $ifc->set($array,                "select",                $flag ? $match : NULL);

        //required flag
        $ifc->set(t("input_required"), "checkbox b", TRUE, $data->get($object, "required"));

        //custom verification
        $ifc->set(t("custom_validation_pcre"), "text 50 b", $flag ? NULL : $match);

        //send confirmation flag, interprets field as email address
        $ifc->set(t("contains_email_send_confirmation"), "checkbox b", TRUE, $data->get($object, "confirm"));

        //do not send data in confirmation flag
        $ifc->set(t("hide_in_confirmation"), "checkbox", TRUE, $data->get($object, "secret"));
        break;

    case "textarea":
//..................................................................................................

        //description
        $ifc->set(t("description"), "texteditor 50x8 bilrt", $data->get($object, "description"));

        //field width in characters
        $ifc->set(t("width"), "text 3 3 :", $data->get($object, "width"));

        //field height in characters
        $ifc->set(t("number_of_rows"), "text 3 3 :b", $data->get($object, "height"));

        //default value
        $ifc->set(t("default"), "textarea 50x8 bl", $data->get($object, "default"));

        //required flag
        $ifc->set(t("input_required"), "checkbox b", TRUE, $data->get($object, "required"));

        //do not send data in confirmation flag
        $ifc->set(t("hide_in_confirmation"), "checkbox", TRUE, $data->get($object, "secret"));
        break;

    case "code":
//..................................................................................................

        //description
        $ifc->set(t("description"), "texteditor 50x8 bilrt", $data->get($object, "description"));

        //code
        $ifc->set(t("html"),                         "textarea 50x16 bl", $data->get($object, "code"));
        $ifc->set(t("hint_html_field_placeholders"), "info b");

        //hidden flag
        $ifc->set(t("show_code_only"), "checkbox b", TRUE, $data->get($object, "codeonly"));

        //default value
        $ifc->set(t("default"), "textarea 50x8 bl", $data->get($object, "default"));

        //prefab verifications
        $array = [" "            => "",
                  t("name")      => "/^[\p{L}\p{P}\p{Zs}]*$/u",                   //name
                  t("street_no") => "/^[\p{L}\p{P}\p{Zs}\p{Nd}]*$/u",             //street
                  t("phone_fax") => "/^[ \/\(\)0-9\+\-]*$/",                      //phone
                  t("email")     => "/^.+@.+\..+$/",                              //email
                  t("url")       => "/^(?:[!#$&-;=?-[\]_a-z~]|%[0-9a-f]{2})*$/i", //url
                  t("number")    => "/^\p{Nd}*$/u"];                              //number
        $match = $data->get($object, "match");
        $flag  = in_array($match, $array);

        $ifc->set(t("input_validation"), "label");
        $ifc->set($array,                "select",                $flag ? $match : NULL);

        //required flag
        $ifc->set(t("input_required"), "checkbox b", TRUE, $data->get($object, "required"));

        //custom verification
        $ifc->set(t("custom_validation_pcre"), "text 50 b", $flag ? NULL : $match);

        //do not send data in confirmation flag
        $ifc->set(t("hide_in_confirmation"), "checkbox", TRUE, $data->get($object, "secret"));
        break;

    case "file":
//..................................................................................................

        //description
        $ifc->set(t("description"), "texteditor 50x8 bilrt", $data->get($object, "description"));

        //maximum file size
        $ifc->set(t("max_file_size_mb"), "text 6 6 :", $data->get($object, "size"));

        //multiple files flag
        $ifc->set(t("multiple_files"), "checkbox b", TRUE, $data->get($object, "multiple"));

        //required flag
        $ifc->set(t("input_required"), "checkbox b", TRUE, $data->get($object, "required"));

        //do not send data in confirmation flag
        $ifc->set(t("hide_in_confirmation"), "checkbox", TRUE, $data->get($object, "secret"));
        break;

    case "hidden":
//..................................................................................................

        //default value
        $ifc->set(t("default"), "textarea 50x8 b", $data->get($object, "default"));

        //send confirmation flag, interprets field as email address
        $ifc->set(t("contains_email_send_confirmation"), "checkbox b", TRUE, $data->get($object, "confirm"));

        //do not send data in confirmation flag
        $ifc->set(t("hide_in_confirmation"), "checkbox", TRUE, $data->get($object, "secret"));
        break;
    };

    echo("</td>" .
         "</tr>");
    ifc_table_close();

    echo("</td>");
};
echo("</tr>");
ifc_table_close();

$ifc->close();