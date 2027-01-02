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

global $profile_message,
       $profile_param,
       $profile_user,
       $profile_email,
       $profile_captcha_key,
       $profile_captcha_code,
       $profile_code;

//load library
if (! cms_load("profile"))
{
    echo(t("msg_unavailable"));
    return;
};

//instantiate
$profile = new profile();
if (! $profile->enabled)
{
    echo(t("msg_unavailable"));
    return;
};

//operator status required for some operations
$profile->operator = TRUE;

//activation
if (streq($profile_message, "activate"))
{
    //seek registration data
    $data = new data("#system/profile.registration");
    if (stre($profile_code) || ($data->get($profile_code) === NULL))
    {
        //not found, invalid code
        echo("<div class=\"response-error\">" .
             t("err_activation_invalid") .
             "</div>");
        return;
    };

    //set profile data
    $profile_data = new profile_data();
    $array        = get_object_vars($profile_data);

    foreach ($array AS $key => $_)
        $profile_data->$key = $data->get($profile_code, $key);

    $profile_data->superuser = "profile";
    $profile_data->enabled   = TRUE;

    //create profile
    if ($profile->add($profile_data))
    {
        //log
        $log = new log();
        $log->access("registered", $profile_data->user);
        $log->user($profile_data->user, $profile_data->email);

        //remove registration data
        $data->del($profile_code);
        $data->save();

        if (headers_sent())
        {
            //success
            echo("<div class=\"response-success\">" .
                 t("msg_account_activated") .
                 "</div>");
            return;
        };

        //encrypt password
        $password = hash64(cms_salt("password") . hash64($profile_data->password));

        //set credentials
        cms_set_cookie(["cms_user"     => $profile_data->user,
                        "cms_password" => $password]);

        //redirect
        header("Location: " . cms_url(["profile_message" => "_activate"]), TRUE, 303);
        exit();
    };

    //error
    echo("<div class=\"response-error\">" .
         t("msg_error") .
         "</div>");
    return;
}

//retrieve profile
elseif (($profile_data = $profile->get(CMS_USER, CMS_DB_PROFILE_USER)) !== FALSE)
{
    if (stre($profile_message)) $profile_message = "edit";
}

//no profile
else
{
    //create new profile
    $profile_data = new profile_data();
    if (stre($profile_message)) $profile_message = "register";
};

//build field configuration
$data = new data("#system/profile");

//categories
$title = [1 => t("user_credentials"),
          2 => t("personal_data"),
          3 => t("contact_information"),
          4 => t("banking_details"),
          5 => t("credit_card_data"),
          6 => t("miscellaneous"),
          7 => t("additional_information")];

//default fields
$field = [1 => [CMS_DB_PROFILE_CODE                  => t("identifier"),
                CMS_DB_PROFILE_USER                  => t("username"),
                CMS_DB_PROFILE_PASSWORD              => t("password")],
          2 => [CMS_DB_PROFILE_COMPANY               => t("organization"),
                CMS_DB_PROFILE_PRENAME               => t("forename"),
                CMS_DB_PROFILE_SURNAME               => t("surname"),
                CMS_DB_PROFILE_STREET                => t("street"),
                CMS_DB_PROFILE_ZIPCODE               => t("zip"),
                CMS_DB_PROFILE_CITY                  => t("city"),
                CMS_DB_PROFILE_COUNTRY               => t("country")],
          3 => [CMS_DB_PROFILE_PHONE_1               => t("phone"),
                CMS_DB_PROFILE_PHONE_2               => t("phone_2"),
                CMS_DB_PROFILE_MOBILE                => t("cell_phone"),
                CMS_DB_PROFILE_FAX                   => t("fax"),
                CMS_DB_PROFILE_EMAIL                 => t("email"),
                CMS_DB_PROFILE_URL                   => t("url")],
          4 => [CMS_DB_PROFILE_ACCOUNT_NUMBER        => t("account_number"),
                CMS_DB_PROFILE_FINANCIAL_INSTITUTION => t("bank"),
                CMS_DB_PROFILE_BANKCODE              => t("bank_code"),
                CMS_DB_PROFILE_ACCOUNT_HOLDER        => t("account_holder")],
          5 => [CMS_DB_PROFILE_CREDIT_CARD_NUMBER    => t("credit_card_number"),
                CMS_DB_PROFILE_CREDIT_INSTITUTE      => t("credit_institution"),
                CMS_DB_PROFILE_CREDIT_CARD_HOLDER    => t("credit_card_holder"),
                CMS_DB_PROFILE_CREDIT_CARD_VALIDITY  => t("expiry")],
          6 => [CMS_DB_PROFILE_COMMENT               => t("remark")]];

//custom fields
for ($i = 1; $i <= 20; $i++)
{
    if (! $_title = $data->get(CMS_DB_PROFILE_CUSTOM_FIELD . $i, "title"))
        $_title = t("custom_field") . " $i";

    $field[7][CMS_DB_PROFILE_CUSTOM_FIELD . $i] = $_title;
};

//read configuration
$visible  = [];
$editable = [];
$required = [];
$mismatch = [];

//registration
if ($flag = in_array($profile_message, ["register", "_register"]))
{
    //remove fields used in registration
    unset($field[1]);
    unset($field[3][CMS_DB_PROFILE_EMAIL]);

    //collect field settings
    foreach ($field AS $key => $value)
    {
        foreach ($value AS $_key => $_)
        {
            //always visible and editable when required during registration
            if ($_flag = $data->get($_key, "required"))
                $required[$key][$_key] = TRUE;
            if ($_flag || $data->get($_key, "visible"))
            {
                $visible[$key][$_key]  = TRUE;
                if ($_flag || $data->get($_key, "editable"))
                    $editable[$key][$_key] = TRUE;
            };
        };
    };
}

//editing
else
{
    //collect field settings
    foreach ($field AS $key => $value)
    {
        foreach ($value AS $_key => $_)
        {
            if ($data->get($_key, "visible"))
            {
                $visible[$key][$_key] = TRUE;
                if ($data->get($_key, "editable"))
                {
                    $editable[$key][$_key] = TRUE;
                    if ($data->get($_key, "required"))
                        $required[$key][$_key] = TRUE;
                };
            };
        };
    };
};

$user_equals_email = ! (bool)$data->get(CMS_DB_PROFILE_USER, "required");

//process form data
while (in_array($profile_message, ["_register", "_edit"]))
{
    //set field data
    if (count($editable) > 0)
    {
        foreach ($editable AS $key => $value)
        {
            foreach ($value AS $_key => $_value)
            {
                if (! isset($profile_param[$_key])) continue;

                switch ($_key)
                {
                default:
//..................................................................................................

                    $_value = $profile_param[$_key];
                    break;

                case CMS_DB_PROFILE_USER:
//..................................................................................................

                    $_value = $profile_param[$_key];

                    //account name taken
                    if (
                         nstre($_value)
                         &&
                         nstreq($_value, $profile_data->user)
                         &&
                         ((new data("#system/permission"))->get("user.$_value") !== NULL)
                       )
                    {
                        $mismatch[$key][$_key] = t("err_username_taken");
                        continue 2;
                    };

                    break;

                case CMS_DB_PROFILE_EMAIL:
//..................................................................................................

                    $_value = $profile_param[$_key];
                    if (stre($_value)) break;

                    //verify email
                    if (! verify_email($_value))
                    {
                        $mismatch[$key][$_key] = t("err_email_invalid");
                        continue 2;
                    };

                    break;

                case CMS_DB_PROFILE_PASSWORD:
//..................................................................................................

                    //keep password
                    if (stre($profile_param[$_key][0])) continue 2;

                    //password and confirmation do not match
                    if (nstreq($profile_param[$_key][0],
                               $profile_param[$_key][1]))
                    {
                        $mismatch[$key][$_key] = t("err_password_mismatch");
                        continue 2;
                    };

                    //password is too short
                    if (strlen($profile_param[$_key][0]) < 4)
                    {
                        $mismatch[$key][$_key] = t("err_password_short");
                        continue 2;
                    };

                    $_value = $profile_param[$_key][0];
                    break;

                case CMS_DB_PROFILE_CREDIT_CARD_VALIDITY:
//..................................................................................................

                    $_value = implode("/", $profile_param[$_key]);
                    break;
                };

                //check if required data is given
                if (isset($required[$key][$_key]) && stre(utf8_trim($_value)))
                {
                    $mismatch[$key][$_key] = t("err_field_empty");
                    continue;
                };

                $profile_data->$_key = $_value;
            };
        };

        //save
        if (
             (count($mismatch) === 0)
             &&
             streq($profile_message, "_edit")
           )
        {
            if ($profile->set($profile_data))
            {
                //keep login after username change
                if (nstreq($profile_data->user, CMS_USER))
                    cms_set_cookie(["cms_user" => $profile_data->user]);

                echo("<div class=\"response-success\">" .
                     t("msg_changes_saved") .
                     "</div>");
            }
            else
            {
                echo("<div class=\"response-error\">" .
                     t("msg_error") .
                     "</div>");
            };

            break;
        };
    };

    //registration

    //verify user
    if (! $user_equals_email)
    {
        $profile_user = stripspaces($profile_user);
        $profile_user = utf8_substr($profile_user, 0, 40);
        $profile_user = utf8_trim($profile_user);
        if (stre($profile_user))
        {
            $mismatch[0]["user"] = t("err_field_empty");
        }
        else
        {
            $permission   = new data("#system/permission");
            $registration = new data("#system/profile.registration");

            if (
                 ($profile->get($profile_user, CMS_DB_PROFILE_USER) !== FALSE)
                 ||
                 ($permission->get("user.$profile_user") !== NULL)
                 ||
                 ($registration->seek(["user" => $profile_user]) !== FALSE)
               )
                $mismatch[0]["user"] = t("err_username_taken");
        };
    };

    //verify email
    if (stre($profile_email))
        $mismatch[0]["email"] = t("err_field_empty");

    elseif (! verify_email($profile_email))
        $mismatch[0]["email"] = t("err_email_invalid");

    elseif ($user_equals_email)
    {
        $profile_user = $profile_email;
        $permission   = new data("#system/permission");
        $registration = new data("#system/profile.registration");

        if (
             ($profile->get($profile_user, CMS_DB_PROFILE_USER) !== FALSE)
             ||
             ($permission->get("user.$profile_user") !== NULL)
             ||
             ($registration->seek(["user" => $profile_user]) !== FALSE)
           )
            $mismatch[0]["email"] = t("err_email_taken");
    };

    //verify captcha
    if (
         cms_load("captcha")
         &&
         ! (new captcha())->verify($profile_captcha_key, $profile_captcha_code)
       )
        $mismatch[0]["captcha"] = t("err_captcha_incorrect"); //captcha mismatch

    //mismatch found
    if (count($mismatch)) break;

    //set registration data
    $code     = unique_id();
    $password = unique_id();
    $registration->set(
        ["user"     => $profile_user,
         "email"    => $profile_email,
         "password" => $password,
         "#expire"  => time() + 86400] +
        get_object_vars($profile_data),
        $code);

    if (

    //save registration data
         $registration->save()
         &&

    //send confirmation mail
         cms_load("smtp")
         &&
         smtp_send($profile_email,
                   t("registration_confirmation"),
                   sprintf(t("mail_registration"),
                           CMS_ROOT_URL,
                           $profile_user,
                           $password,
                           cms_url(["profile_message" => "activate",
                                    "profile_code"    => $code])))
       )
    {
        //success
        echo("<div class=\"response-success\">" .
             t("msg_registration_done") .
             "<div>");
        return;
    };

    //error
    echo("<div class=\"response-error\">" .
         t("msg_error") .
         "</div>");

    break;
};

//display
echo("<section id=\"profile\" " .
              "class=\"profile\">");

insert("top");

echo("<form action=\"" . x(cms_url()) . "#profile\" " .
           "method=\"post\">");

//display activation message
if (streq($profile_message, "_activate"))
    echo("<div class=\"response-success\">" .
         t("msg_account_activated") .
         "</div>");

if ($flag)
{
    //title
    echo("<h2>" .
         t("registration") .
         "</h2>");

    //display mismatch message
    if (count($mismatch) > 0)
        echo("<div class=\"response-error\">" .
             t("err_revise_input") .
             "</div>");

    //user
    if (! $user_equals_email)
    {
        $_mismatch = isset($mismatch[0]["user"]);
        echo("<div class=\"p" . ($_mismatch ? " profile-mismatch" : "") . "\">" .

             "<label for=\"profile-user\">" .
             "* " . t("username") .
             "</label><br>");

        if ($_mismatch)
            echo("<div>" .
                 x($mismatch[0]["user"]) .
                 "</div>");

        echo("<input id=\"profile-user\" " .
                    "name=\"profile_user\" " .
                    "type=\"text\" " .
                    "value=\"" . x($profile_user) . "\">" .

             "</div>"); //p
    };

    //email
    $_mismatch = isset($mismatch[0]["email"]);
    echo("<div class=\"p" . ($_mismatch ? " profile-mismatch" : "") . "\">" .

         "<label for=\"profile-email\">" .
         "* " . t("email") .
         "</label><br>");

    if ($_mismatch)
        echo("<div>" .
             x($mismatch[0]["email"]) .
             "</div>");

    echo("<input id=\"profile-email\" " .
                "name=\"profile_email\" " .
                "type=\"text\" " .
                "value=\"" . x($profile_email) . "\">" .

         "</div>"); //p

    //captcha
    if (cms_load("captcha"))
    {
        //create captcha
        $captcha = (new captcha())->create();

        //start output
        if ($captcha !== FALSE)
        {
            $_mismatch = isset($mismatch[0]["captcha"]);
            echo("<div class=\"p" . ($_mismatch ? " profile-mismatch" : "") . "\">" .

                 "<label for=\"profile-captcha\">" .
                 "* " . t("captcha") .
                 "</label><br>");

            if ($_mismatch)
                echo("<div>" .
                     x($mismatch[0]["captcha"]) .
                     "</div>");

            //captcha input
            echo("<input id=\"profile-captcha\" " .
                        "name=\"profile_captcha_key\" " .
                        "type=\"text\" " .
                        "value=\"\"><br>" .

                 "<small>" .
                 t("hint_captcha") .
                 "</small><br>" .

            //verification code
                 "<input name=\"profile_captcha_code\" " .
                        "type=\"hidden\" " .
                        "value=\"" . x($captcha["code"]) . "\">" .
                 "<img src=\"" . x($captcha["image"]) . "\" " .
                      "width=\"" . x($captcha["width"]) . "\" " .
                      "height=\"" . x($captcha["height"]) . "\" " .
                      "alt=\"" . t("captcha") . "\">" .

                 "</div>"); //p
        };
    };
};

//generate input form
foreach ($visible AS $key => $value)
{
    //title
    echo("<h2>" .
         $title[$key] .
         "</h2>");

    //display mismatch message
    if (! $flag && (count($mismatch) > 0))
    {
        echo("<div class=\"response-error\">" .
             t("err_revise_input") .
             "</div>");
        $flag = TRUE;
    };

    //content
    foreach ($value AS $_key => $_)
    {
        $_value    = $profile_data->$_key;
        $id        = "profile-" . preg_replace("/[^0-9a-zA-Z]+/", "-", $_key);
        $name      = isset($editable[$key][$_key]) ? "profile_param[" . x($_key) . "]" : "";
        $_mismatch = isset($mismatch[$key][$_key]);
        $required  = isset($required[$key][$_key]);
        $_flag     = TRUE;

        switch ($_key)
        {
        default:
//..................................................................................................

            echo("<div class=\"p" . ($_mismatch ? " profile-mismatch" : "") . "\">" .
                 "<label for=\"$id\">" .
                 ($required ? "* " : "") . x($field[$key][$_key]) .
                 "</label><br>");
            break;

        case CMS_DB_PROFILE_PASSWORD:
        case CMS_DB_PROFILE_CREDIT_CARD_VALIDITY:
//..................................................................................................

            echo("<fieldset" . ($_mismatch ? " class=\"profile-mismatch\"" : "") . ">" .
                 "<legend>" .
                 ($required ? "* " : "") . x($field[$key][$_key]) .
                 "</legend>");
            $_flag = FALSE;
            break;
        };

        if ($_mismatch)
            echo("<div>" .
                 x($mismatch[$key][$_key]) .
                 "</div>");

        switch ($_key)
        {
        case CMS_DB_PROFILE_CODE:
        case CMS_DB_PROFILE_USER:
        case CMS_DB_PROFILE_COMPANY:
        case CMS_DB_PROFILE_PRENAME:
        case CMS_DB_PROFILE_SURNAME:
        case CMS_DB_PROFILE_STREET:
        case CMS_DB_PROFILE_ZIPCODE:
        case CMS_DB_PROFILE_CITY:
        case CMS_DB_PROFILE_COUNTRY:
        case CMS_DB_PROFILE_PHONE_1:
        case CMS_DB_PROFILE_PHONE_2:
        case CMS_DB_PROFILE_MOBILE:
        case CMS_DB_PROFILE_FAX:
        case CMS_DB_PROFILE_EMAIL:
        case CMS_DB_PROFILE_URL:
        case CMS_DB_PROFILE_ACCOUNT_NUMBER:
        case CMS_DB_PROFILE_FINANCIAL_INSTITUTION:
        case CMS_DB_PROFILE_BANKCODE:
        case CMS_DB_PROFILE_ACCOUNT_HOLDER:
        case CMS_DB_PROFILE_CREDIT_INSTITUTE:
        case CMS_DB_PROFILE_CREDIT_CARD_HOLDER:
        default:
//..................................................................................................

            //fixed
            if (stre($name))
            {
                echo(stre($_value) ? t("no_value") : x($_value));
                break;
            };

            //editable
            echo("<input id=\"$id\" " .
                        "name=\"$name\" " .
                        "type=\"text\" " .
                        "value=\"" . x($_value) . "\">");
            break;

        case CMS_DB_PROFILE_PASSWORD:
//..................................................................................................

            //fixed
            if (stre($name))
            {
                echo("****");
                break;
            };

            //editable
            if (! $mismatch)
                echo("<div class=\"p\">" .
                     t("hint_password_keep") .
                     "</div>");

            echo("<div class=\"p\">" .
                 "<label for=\"$id\">" .
                 x($field[$key][$_key]) .
                 "</label><br>" .
                 "<input id=\"$id\" " .
                        "name=\"" . $name . "[0]\" " .
                        "type=\"password\"><br>" .
                 "</div>" . //p

                 "<div class=\"p\">" .
                 "<label for=\"$id-confirmation\">" .
                 "* " . t("password_confirmation") .
                 "</label><br>" .
                 "<input id=\"$id-confirmation\" " .
                        "name=\"" . $name . "[1]\" " .
                        "type=\"password\">" .
                 "</div>"); //p
            break;

        case CMS_DB_PROFILE_CREDIT_CARD_VALIDITY:
//..................................................................................................

            //fixed
            if (stre($name))
            {
                echo(stre($_value) ? t("no_value") : x($_value));
                break;
            };

            //editable
            $_value = explode("/", $_value);

            select(["01" => "01", "02" => "02", "03" => "03", "04" => "04",
                    "05" => "05", "06" => "06", "07" => "07", "08" => "08",
                    "09" => "09", "10" => "10", "11" => "11", "12" => "12"],
                   $_value[0] ?: date("m"),
                   $name . "[0]");
            echo(" / " .
                 "<input id=\"$id\" " .
                        "name=\"" . $name . "[1]\" " .
                        "type=\"text\" " .
                        "value=\"" . x($_value[1] ?? date("Y")) . "\" " .
                        "size=\"4\">");
            break;

        case CMS_DB_PROFILE_COMMENT:
//..................................................................................................

            //fixed
            if (stre($name))
            {
                echo(stre($_value) ? t("no_value") : x($_value));
                break;
            };

            //editable
            echo("<textarea id=\"$id\" " .
                           "name=\"$name\">\n" .
                 x($_value) .
                 "</textarea>");
            break;
        };

        echo($_flag ? "</div>" : "</fieldset>");
    };
};

switch ($profile_message)
{
case "register":
case "_register":
//..................................................................................................

    //submit button
    echo("<div class=\"p\">" .
         "<button name=\"profile_message\" " .
                 "type=\"submit\" " .
                 "value=\"_register\">" .
         t("create_account") .
         "</button>" .
         "</div>"); //p

    break;

default:
case "_activate":
case "edit":
case "_edit":
//..................................................................................................

    //save button
    if (count($editable) > 0)
        echo("<div class=\"p\">" .
             "<button name=\"profile_message\" " .
                     "type=\"submit\" " .
                     "value=\"_edit\">" .
             t("command_save") .
             "</button>" .
             "</div>"); //p

    break;
};

echo("</form>");

insert("bottom");
permission(["" => t("access")]);

echo("</section>"); //profile