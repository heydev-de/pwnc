<?php /*

   PWNC Web Platform
   Copyright © 2026–present Patrick Heyer
   https://pwnc.it

   This software is subject to the included license.
   Please see /LICENSE.md for full details.

*/

namespace cms;

//==================================================================================================
//   AGENT CLASS
//==================================================================================================

define("CMS_AGENT_TEMPLATE_PATH",    CMS_PATH . "#json/agent/");
define("CMS_AGENT_DATA_PATH",        CMS_DATA_PATH . "#agent/");
define("CMS_AGENT_REQUEST_LIMIT",    100);
define("CMS_AGENT_REQUEST_TIMEOUT",  1800);
define("CMS_AGENT_RESPONSE_LIMIT",   33554432);
define("CMS_AGENT_RESUME_LIMIT",     5);
define("CMS_AGENT_RETRY_DELAY",      3);
define("CMS_AGENT_RETRY_LIMIT",      30);
define("CMS_AGENT_REPEAT_LIMIT",     3);
define("CMS_AGENT_EMPTY_LIMIT",      3);
define("CMS_AGENT_CACHE_TTL",        3600);
define("CMS_AGENT_COMPACT_RATIO",    0.25);
define("CMS_AGENT_COMPACT_TEXT",     "~~~ compacted ~~~");
define("CMS_AGENT_COMPACT_TYPE",     ["all", "attachments", "memories", "results", "skills"]);
define("CMS_AGENT_COMPACT_TOOL",     ["memory_recall" => "memories", "resources_read" => "skills"]);
define("CMS_AGENT_LIMIT_TEXT",       "~~~ compacted: context limit ~~~");
define("CMS_AGENT_REJECT_TEXT",      "~~~ binary data removed after error ~~~");
define("CMS_AGENT_OMITTED_TEXT",     "~~~ omitted ~~~");
define("CMS_AGENT_TOOL_INPUT_LIMIT", 150);
define("CMS_AGENT_INFO_SEPARATOR",   "\u{E000}");
define("CMS_AGENT_JSON_FLAG",        JSON_UNESCAPED_SLASHES | JSON_UNESCAPED_UNICODE | JSON_INVALID_UTF8_SUBSTITUTE);

//related functions
//--------------------------------------------------------------------------------------------------

function agent_api_list()
{
    if (($hdir = opendir(CMS_AGENT_TEMPLATE_PATH)) === FALSE) return [];

    $array = [];
    while (($file_object = readdir($hdir)) !== FALSE)
    {
        if (preg_match("/^(.+)\.json$/i", $file_object, $match))
            $array[$match[1]] = $match[1];
    };

    closedir($hdir);
    ksort($array, SORT_NATURAL);

    return $array;
};

//--------------------------------------------------------------------------------------------------

function agent_template_read($api)
{
    $buffer = read_file(CMS_AGENT_TEMPLATE_PATH . $api . ".json");
    if ($buffer === FALSE) return NULL;

    $template = json_decode($buffer, TRUE);
    return is_array($template) ? $template : NULL;
};

//--------------------------------------------------------------------------------------------------

function agent_option_parse($text)
{
    $array = [];
    foreach (preg_split("/\r?\n/", $text, -1, PREG_SPLIT_NO_EMPTY) AS $line)
    {
        $pos = strpos($line, "=");
        if (! $pos) continue;

        $key = trim(substr($line, 0, $pos));
        if ($key === "") continue;

        $value = trim(substr($line, $pos + 1));
        if (is_numeric($value))                    $value = $value + 0;
        elseif (strcasecmp($value, "true")  === 0) $value = TRUE;
        elseif (strcasecmp($value, "false") === 0) $value = FALSE;

        $array[$key] = $value;
    };

    return $array;
};

//--------------------------------------------------------------------------------------------------

function agent_start($user,
                     $message,
                     $owner      = NULL,
                     $id         = NULL,
                     $option     = NULL,
                     &$error     = NULL,
                     $attachment = [])
{
    $owner ??= CMS_SUPERUSER;

    //outrank separator of message
    $message = agent::info_append($message);

    //precheck
    $agent = new agent($user, $owner, $id, $option);
    if (nstre($error = $agent->error)) return FALSE;

    //store or reference attachments
    if (! $agent->attach($attachment))
    {
        $error = $agent->error;
        return FALSE;
    };

    //open conversation
    $id    = $agent->send_message($message, $owner) ? $agent->id : FALSE;
    $error = $agent->error;

    return $id;
};

class agent
{

//properties
//--------------------------------------------------------------------------------------------------

    public $id               = NULL;  //context id
    public $error            = NULL;  //error message
    public $resume_count     = 0;     //number of resumes
    public $queue            = NULL;  //turn queue

    //agent
    private $user            = NULL;  //username
    private $owner           = NULL;  //conversation owner
    private $data_path       = "";    //conversation directory

    //provider
    private $template        = NULL;  //provider template
    private $option          = [];    //placeholder values
    private $option_raw      = NULL;  //original option parameter
    private $capability      = [];    //unsupported or disabled capabilities
    private $binary_type     = [];    //available binary part types
    private $inspect_type    = [];    //available inspect block types
    private $text_enabled    = TRUE;  //text output enabled
    private $tool_list       = [];    //provider shaped tool list

    //mcp
    private $mcp_local       = NULL;  //local mcp client
    private $mcp_tool_list   = [];    //mcp tool list
    private $mcp_token       = NULL;  //hashed authorization token
    private $mcp_registry    = NULL;  //mcp server registry
    private $mcp_client      = [];    //remote mcp clients
    private $mcp_masked      = [];    //server entries without tokens
    private $mcp_enabled     = FALSE; //tool access via mcp

    //context
    private $context_offset  = 0;     //imported context bytes
    private $context_hfile   = NULL;  //locked context file handle
    private $message         = [];    //provider shaped message list
    private $message_file    = [];    //attachments by message index
    private $compactable     = [];    //tool names by tool result entry index
    private $system_prompt   = FALSE; //system prompt or mcp endpoint stored
    private $usage_total     = [];    //accumulated token usage

    //entry index
    private $last_start_id   = 0;     //last user message entry index
    private $last_foreign_id = 0;     //last foreign message or result entry index
    private $last_stop_id    = 0;     //last closing stop entry index
    private $last_reply_time = 0;     //last reply entry time

    //attachment
    private $attachment      = [];    //pending attachments
    private $reference       = [];    //pending references to attachments
    private $reply_file      = [];    //pending attachments of reply

    //tool call
    private $call_count      = [];    //repeated tool call occurrences
    private $call_open       = [];    //tool names by unanswered call id

    //request
    private $request_limit   = 0;     //max requests per run
    private $request_timeout = 0;     //seconds per request
    private $retry_delay     = 0;     //seconds between retries
    private $request_prev    = [];    //previous request
    private $request_size    = 0;     //last request length
    private $request_error   = "";    //last request failure
    private $binary          = NULL;  //binary extraction of last response

    //run
    private $interrupted     = FALSE; //interrupt signal set
    private $finish_reason   = NULL;  //run finish reason
    private $task_completed  = FALSE; //task completed in current turn
    private $task_summary    = NULL;  //summary of completed task
    private $task_compact    = [];    //compaction types requested by completed task

//constructor
//--------------------------------------------------------------------------------------------------

    function __construct($user,
                         $owner  = NULL,
                         $id     = NULL,
                         $option = NULL)
    {
        //context id
        $this->id = nstre($id) ? encode_filename($id) : self::generate_id();

        //retrieve agent data
        $this->user = $user;
        $data = (new data("#system/permission"))->get("user.$user");
        if (! $data) { $this->error = "Unknown user."; return; };

        //create conversation directory
        $this->owner     = $owner ?? CMS_SUPERUSER;
        $this->data_path = CMS_AGENT_DATA_PATH .
                           encode_filename($this->owner) . "/" .
                           encode_filename($user) . "/";
        if (! mkpath($this->data_path)) { $this->error = "Can not create directory."; return; };

        //open turn queue
        if (! cms_load("agent_queue")) { $this->error = "Internal error."; return; };
        $this->queue = new agent_queue($this->data_path, $this->id);

        //retrieve provider template
        $buffer = read_file(CMS_AGENT_TEMPLATE_PATH . ($data["api"] ?? "") . ".json");
        if ($buffer === FALSE) { $this->error = "No provider template."; return; };

        //decode
        $this->template = json_decode($buffer, TRUE);
        if (! is_array($this->template)) { $this->error = "Invalid provider template."; return; };

        //preserve options
        $this->option_raw = $option;

        //combine options
        $this->option = self::template_option_combine($data, $this->template, $option);

        //unsupported or disabled capabilities
        $this->capability = array_intersect(
            split_ws(($data["capability_unsupported"] ?? "") . " " . ($data["capability_disabled"] ?? "")),
            self::template_capability_extract($this->template));

        //tool access unless disabled
        $this->mcp_enabled = ! array_intersect($this->capability, self::template_tool_extract($this->template));

        //text output unless disabled
        $this->text_enabled = ! in_array("text", $this->capability, TRUE);

        //binary types unless disabled
        $this->binary_type = array_filter(
            (array)($this->template["result"]["part"]["binary"] ?? []),
            fn($entry) => ! in_array($entry["block"]["type"] ?? "", $this->capability, TRUE));

        //inspect types unless disabled
        $this->inspect_type = isset($this->template["result"]["part"]["attach"]) ? array_filter(
            (array)($this->template["result"]["part"]["inspect"] ?? []),
            fn($entry) => ! in_array($entry["type"] ?? "", $this->capability, TRUE)) : [];

        //essential configuration
        foreach ((array)($this->template["required"] ?? []) AS $value)
        {
            if (stre($this->option[$value] ?? ""))
                { $this->error = "$value not configured."; return; };
        };

        //set limits
        $this->request_limit   = (int)($this->option["limit"]       ?? CMS_AGENT_REQUEST_LIMIT);
        $this->request_timeout = (int)($this->option["timeout"]     ?? CMS_AGENT_REQUEST_TIMEOUT);
        $this->retry_delay     = (int)($this->option["retry_delay"] ?? CMS_AGENT_RETRY_DELAY);

        //default system settings
        $this->option += array_filter(self::template_option_system($this->template), "is_string");
    }

//methods
//--------------------------------------------------------------------------------------------------

    function send_message($message,
                          $user)
    {
        if (nstre($this->error)) return FALSE; //error

        //pending attachments
        $attachment = array_values($this->attachment + $this->reference);
        if (stre($message) && ! $attachment) return FALSE; //no message

        //read turn queue
        $turn = $this->queue->turn_get();
        $flag = ($turn !== FALSE) && ! cms_flag_get("agent.delete." . $this->daemon_key()); //context not deleted
        if ($flag)
        {
            $callback = $this->option["callback"] ?? NULL;
            $option   = ["from" => ($user === NULL) ? NULL : "user.$user", "attachment" => $attachment];

            //turn open
            if (is_array($turn))
            {
                //queue message
                $flag = $this->run_queue() && $this->queue->entry_add(
                            $callback, [[$this->generate_user_prompt($message, $user), "message", $option]]);
            }

            //existing conversation
            elseif ($this->context_exists())
            {
                //add message to context and start run
                $flag = $this->context_add($this->generate_user_prompt($message, $user), "message", $option) &&
                        $this->run_queue();
            }

            //new conversation
            else
            {
                //start run
                $flag = $this->run_queue($message, $user, $attachment);
            };

            //open turn
            if ($flag && ! is_array($turn)) $flag = $this->queue->turn_open($callback);
        };
        $this->queue->close(); //close turn queue

        if (! $flag) //not sent
        {
            $this->detach();
            return FALSE;
        };

        //clear pending attachments
        $this->attachment = [];
        $this->reference  = [];

        cms_daemon_run();
        return TRUE;
    }

//--------------------------------------------------------------------------------------------------

    static function interrupt($owner,
                              $user,
                              $id)
    {
        $key = "$owner.$user.$id";

        //signal queued or active run
        if (! cms_flag_set("agent.interrupt.$key")) return FALSE;

        //no run -> clear signal
        if (! cms_daemon_exists("agent.run.$key")) cms_flag_del("agent.interrupt.$key");

        return TRUE;
    }

//--------------------------------------------------------------------------------------------------

    static function delete($owner,
                           $user,
                           $id)
    {
        $key = "$owner.$user.$id";

        //signal queued or active run
        if (! cms_flag_set("agent.interrupt.$key") || ! cms_flag_set("agent.delete.$key")) return FALSE;
        if (cms_daemon_exists("agent.run.$key")) return TRUE;

        //no run -> delete context
        return self::context_delete(
            CMS_AGENT_DATA_PATH . encode_filename($owner) . "/" . encode_filename($user) . "/",
            encode_filename($id), $key, $user, $id);
    }

//--------------------------------------------------------------------------------------------------
//   TOKEN
//--------------------------------------------------------------------------------------------------

    private function token_issue()
    {
        //generate tagged temporary authorization token
        $token           = cms_token_tag();
        $this->mcp_token = hash64($token);

        $data = new data("#system/permission.token");
        $data->set(["owner" => $this->owner,
                    "user"  => $this->user,
                    "id"    => $this->id],
                   $this->mcp_token);
        return $data->save(NULL, TRUE) ? $token : FALSE;
    }

//--------------------------------------------------------------------------------------------------

    private function token_revoke()
    {
        if (stre($this->mcp_token)) return FALSE;

        //remove temporary authorization token
        $data = new data("#system/permission.token");
        $data->del($this->mcp_token);
        if (! $data->save(NULL, TRUE)) return FALSE;

        $this->mcp_token = NULL;
        return TRUE;
    }

//--------------------------------------------------------------------------------------------------
//   QUEUE
//--------------------------------------------------------------------------------------------------

    private function queue_adopt()
    {
        //read turn queue
        $turn = $this->queue->turn_get();
        if ($turn === FALSE) return NULL;  //corrupted
        if ($turn === NULL)  return FALSE; //no turn

        //open context
        $hfile = fopen($this->context_path(), "ab");
        if ($hfile === FALSE) return NULL;

        //lock context
        flock($hfile, LOCK_EX);
        $this->context_hfile = $hfile;

        //adopt entries of turn callback
        $flag = FALSE; //no entries added
        foreach ($turn["entry"] AS $entry)
        {
            //entry of different callback
            if ($entry["callback"] !== $turn["callback"]) continue;

            //entry not in context
            if (! $this->queue->done_get($entry["id"]))
            {
                $index = $this->context_add($entry["data"], $entry["type"], $entry["option"]);
                if ($index === FALSE) break; //keep failed and later entries

                $flag = TRUE;
            };

            $this->queue->entry_consume($entry);
        };

        //unlock context
        $this->context_hfile = NULL;
        fclose($hfile);

        return $flag;
    }

//--------------------------------------------------------------------------------------------------

    function queue_remove($entry_id,
                          $user = NULL)
    {
        //read turn queue
        $turn = $this->queue?->turn_get();

        //remove entry
        $removed = NULL;
        foreach (is_array($turn) ? $turn["entry"] : [] AS $entry)
        {
            if (

            //different entry
                 ($entry["id"] !== $entry_id)
                 ||

            //tool result
                 ($entry["type"] !== "message")
                 ||

            //tool call
                isset($entry["option"]["tools"])
               )
                continue;

            $from = $entry["option"]["from"] ?? NULL;
            if (($user !== NULL) && ($from !== "user.$user")) continue; //different sender

            $this->queue->entry_remove($entry);
            $removed = $entry;
        };

        $this->queue?->close(); //close turn queue
        if (! $removed) return FALSE;

        //inform interrupted callers
        $callback = $removed["callback"];
        $left     = array_column(array_filter($turn["entry"], fn($entry) => $entry["id"] !== $entry_id), "callback");
        if (($callback !== NULL) && ! in_array($callback, [$turn["callback"], ...$left], TRUE))
            self::answer_call($callback, $this->user, $this->id, "", TRUE, "Call cancelled by operator.");

        return TRUE;
    }

//--------------------------------------------------------------------------------------------------

    function queue_list()
    {
        $turn = $this->queue?->turn_get(TRUE);
        $list = [];

        foreach (is_array($turn) ? $turn["entry"] : [] AS $entry)
            $list[]  = ["time" => $entry["time"], "index" => NULL] +
                       $this->context_entry($entry["data"], $entry["type"], $entry["option"]);

        return $list;
    }

//--------------------------------------------------------------------------------------------------
//   CONTEXT
//--------------------------------------------------------------------------------------------------

    private function context_path()
    {
        return $this->data_path . $this->id . ".json";
    }

//--------------------------------------------------------------------------------------------------

    private function context_exists()
    {
        $path = $this->context_path();
        return is_file($path) && filesize($path);
    }

//--------------------------------------------------------------------------------------------------

    private function context_add($data,
                                 $type   = "message",
                                 $option = [])
    {
        $hfile = $this->context_hfile ?? fopen($this->context_path(), "ab");
        if ($hfile === FALSE) return FALSE;

        //lock context
        flock($hfile, LOCK_EX);

        //use length of file as new entry index
        fseek($hfile, 0, SEEK_END);
        $offset = ftell($hfile);

        //append
        $line = json_encode(["time" => time(), "index" => $offset] + $this->context_entry($data, $type, $option),
                            CMS_AGENT_JSON_FLAG) . "\n";
        $flag = fwrite($hfile, $line);
        if (! $this->context_hfile) fclose($hfile);

        return ($flag === FALSE) ? FALSE : $offset;
    }

//--------------------------------------------------------------------------------------------------

    private function context_entry($data,
                                   $type,
                                   $option)
    {
        //build context entry
        $from  = $option["from"] ?? NULL;
        $entry = ["type" => $type];
        if ($from !== NULL) $entry["from"] = $from;

        //detect shaping template section
        $section = match ($type)
        {
            "message" => match ($from)
            {
                "system"              => "system",
                "user." . $this->user => "assistant",
                default               => "user"
            },
            "result"  => "result",
            default   => NULL
        };

        //path to text content within provider shaped data
        if (isset($section))
        {
            $text_path = $this->template["text"][$section] ?? NULL;
            if (nstre($text_path)) $entry["text_path"] = $text_path;
        };

        //payload
        $entry["data"] = $data;
        if (! blank($option["tools"]))           $entry["tools"]      = $option["tools"];
        if (nstre($option["reasoning"] ?? NULL)) $entry["reasoning"]  = $option["reasoning"];
        if (! blank($option["usage"]))         { $entry["usage"]      = $option["usage"];
                                                 $entry["total"]      = $this->usage_total; };
        if (! blank($option["attachment"]))      $entry["attachment"] = $option["attachment"];
        if ($option["skip"] ?? FALSE)            $entry["skip"]       = TRUE;
        if (isset($option["queue"]))             $entry["queue"]      = $option["queue"];

        return $entry;
    }

//--------------------------------------------------------------------------------------------------

    private static function context_delete($dir,
                                           $name,
                                           $key,
                                           $user,
                                           $id)
    {
        if (! cms_load("agent_queue")) return FALSE; //internal error

        //read turn queue
        $path  = "$dir$name";
        $queue = new agent_queue($dir, $name);
        $turn  = $queue->turn_get();

        //delete attachments
        $folder = "$path/";
        if (is_dir($folder))
        {
            foreach (array_diff(scandir($folder), [".", ".."]) AS $file)
            {
                unlink($folder . $file);

                //delete image cache
                image_processor::cache_delete(image_processor::cache_url($folder . $file));
            };

            rmdir($folder);
        };

        //delete context
        if (is_file("$path.json") && ! unlink("$path.json")) { $queue->close(); return FALSE; };

        //delete turn queue
        $queue->delete();

        //clear signals
        cms_flag_del("agent.interrupt.$key");
        cms_flag_del("agent.delete.$key");

        //answer waiting callers
        $callback = array_merge([$turn["callback"] ?? NULL], array_column($turn["entry"] ?? [], "callback"));
        foreach (array_unique(array_filter($callback), SORT_REGULAR) AS $_callback)
            self::answer_call($_callback, $user, $id, "", TRUE, "Context deleted.");

        return TRUE;
    }

//--------------------------------------------------------------------------------------------------

    function context_restore()
    {
        $this->message        = [];
        $this->message_file   = [];
        $this->compactable    = [];
        $this->call_count     = [];
        $this->call_open      = [];
        $this->context_offset = 0;

        $this->queue->done_clear();
        return $this->context_import();
    }

//--------------------------------------------------------------------------------------------------

    private function context_import()
    {
        $path = $this->context_path();
        if (! is_file($path)) return TRUE; //no context to import

        $hfile = fopen($path, "rb");
        if ($hfile === FALSE) { $this->error = "Cannot open context."; return FALSE; };

        flock($hfile, LOCK_SH);
        fseek($hfile, $this->context_offset);

        $flag      = FALSE;
        $completed = []; //task_completed call ids

        //import messages since last call
        while (($line = fgets($hfile)) !== FALSE)
        {
            $json = json_decode($line, TRUE);

            //context corrupted
            if (! is_array($json))
            {
                fclose($hfile);
                $this->error = "Context corrupted.";
                return FALSE;
            };

            $type  = $json["type"] ?? "";
            $index = (int)($json["index"] ?? 0);

            //queue entry in context
            if (isset($json["queue"])) $this->queue->done_set($json["queue"]);

            //seed entry
            $this->system_prompt = $this->system_prompt ||
                in_array($type, ["system", "mcp"], TRUE) ||
                (($json["from"] ?? NULL) === "system");

            switch ($type)
            {
            case "system":

                $this->option["system"] = (string)$json["data"];
                break;

            case "mcp":

                //restore mcp endpoint
                $this->option["mcp_url"]  = (string)($json["data"]["url"]  ?? $this->option["mcp_url"]);
                $this->option["mcp_name"] = (string)($json["data"]["name"] ?? $this->option["mcp_name"]);
                break;

            case "request":

                //diff baseline across runs
                $this->request_prev = array_replace($this->request_prev, (array)($json["data"]["body"] ?? []));
                break;

            case "message":
            case "result":

                //append replayed message, system prompt first
                $skip = $json["skip"] ?? FALSE;
                $key  = (($json["from"] ?? NULL) === "system") ? -1 : $index;
                if (! $skip)
                    $this->message_append(
                        $json["data"], $type, $key, $json["tools"] ?? NULL, $json["attachment"] ?? NULL);

                //foreign entry
                if (! in_array($json["from"] ?? NULL, ["system", "user." . $this->user], TRUE))
                {
                    $this->last_foreign_id = max($this->last_foreign_id, $index);
                    if ($type === "message") $this->last_start_id = $index; //user message
                };

                foreach ((array)($json["tools"] ?? []) AS $entry)
                {
                    //count tool calls
                    if (isset($entry["hash"]))
                        $this->call_count[$entry["hash"]] = ($this->call_count[$entry["hash"]] ?? 0) + 1;

                    //track unanswered tool calls
                    $id = $entry["id"] ?? "";
                    if ($type === "result")
                        unset($this->call_open[$id]);
                    elseif (! isset($entry["result_path"]) && ! isset($entry["server"]))
                        $this->call_open[$id] = $entry["name"] ?? "";

                    //check if task is completed in current turn
                    if (($entry["name"] ?? "") === "task_completed")                     $completed[$id]       = TRUE;
                    if (isset($completed[$id]) && (($entry["error"] ?? TRUE) === FALSE)) $this->task_completed = TRUE;
                };

                if (isset($json["total"])) $this->usage_total = $json["total"];

                //keep reply time
                if ($json["usage"] ?? NULL) $this->last_reply_time = (int)($json["time"] ?? 0);
                $flag = TRUE;
                break;

            case "compress":

                $this->compact_content((int)$json["data"]);
                $this->compact_binary((int)$json["data"]);
                unset($this->compactable[(int)$json["data"]]);
                break;

            case "compress_limit":

                $this->compact_content((int)$json["data"], CMS_AGENT_LIMIT_TEXT);
                $this->compact_binary((int)$json["data"],  CMS_AGENT_LIMIT_TEXT);
                unset($this->compactable[(int)$json["data"]]);
                break;

            case "compress_text":

                $this->compact_content((int)$json["data"]);
                break;

            case "compress_binary":

                $this->compact_binary((int)$json["data"]);
                break;

            case "compress_reasoning":

                $this->compact_reasoning((int)$json["data"]);
                break;

            case "reject":

                $this->compact_binary((int)$json["data"], CMS_AGENT_REJECT_TEXT);
                break;

            case "stop":

                //stop ends turn unless run was resumed
                if (($json["data"]["reason"] ?? "") !== "Process was killed.")
                {
                    $this->task_completed = FALSE;
                    $this->last_stop_id   = $index;
                };
            };
        };

        $this->context_offset = ftell($hfile); //store position
        fclose($hfile);

        //order by index
        if ($flag) ksort($this->message);

        return TRUE;
    }

//--------------------------------------------------------------------------------------------------

    private function context_overflow($response)
    {
        $pattern = $this->template["overflow"] ?? NULL;
        if (stre($pattern)) return FALSE;

        //reported as error
        $error = array_get_path($response, $this->template["value"]["error"] ?? "");
        if (is_scalar($error) && nstre($error) && preg_match($pattern, $error)) return $error;

        //reported as stop reason
        $reason = array_get_path($response, $this->template["value"]["reason"] ?? "");
        return is_scalar($reason) && nstre($reason) && preg_match($pattern, $reason) ? $reason : FALSE;
    }

//--------------------------------------------------------------------------------------------------

    private function context_compact($type  = NULL,
                                     $count = 1)
    {
        //overflow compacts all types up to a target
        $overflow = $type === NULL;

        //selected types
        $type = array_intersect(array_filter((array)($type ?? "all"), "is_string"), CMS_AGENT_COMPACT_TYPE);
        if (in_array("all", $type, TRUE)) $type = array_diff(CMS_AGENT_COMPACT_TYPE, ["all"]);

        $binary = in_array("attachments", $type, TRUE);
        $marker = $overflow ? CMS_AGENT_LIMIT_TEXT : CMS_AGENT_COMPACT_TEXT;
        $block  = [];   //turn => [tokens, indexes]
        $list   = NULL; //compactable indexes since last request
        $input  = NULL; //tokens sent with last request
        $output = 0;    //tokens answered to last request

        //read context file
        if ($overflow)
        {
            $path = $this->context_path();

            if (is_file($path) && ($hfile = fopen($path, "rb")))
            {
                flock($hfile, LOCK_SH);
                $list = [];

                while (($line = fgets($hfile)) !== FALSE)
                {
                    $json  = json_decode($line, TRUE);
                    $index = (int)($json["index"] ?? 0);

                    if (! in_array($json["type"] ?? "", ["message", "result"], TRUE)) continue;

                    //collect entries since last request
                    if (isset($this->compactable[$index])) $list[] = $index;
                    if (! ($json["usage"] ?? NULL)) continue; //no usage

                    //growth of prompt is the cost of the entries
                    $_input = (int)($json["usage"]["input"] ?? 0) + (int)($json["usage"]["cache"] ?? 0);
                    if ($list) $block[] = [($input === NULL) ? NULL : max(0, $_input - $input - $output), $list];

                    $input  = $_input;
                    $output = (int)($json["usage"]["output"] ?? 0);
                    $list   = [];
                };

                fclose($hfile);
            };

            //target for overflow, doubled with every try
            $ratio  = min(1, CMS_AGENT_COMPACT_RATIO * 2 ** ($count - 1));
            $target = max(1, (int)($ratio * ($input ?: $this->request_size / 4)));
        };

        //entries without measure
        $list ??= array_keys($this->compactable);
        if ($list) $block[] = [NULL, $list];

        $freed = NULL;
        $first = NULL; //first compacted entry

        foreach ($block AS [$value, $list])
        {
            if ($overflow && ($freed >= $target)) break; //target reached

            $bytes = 0;

            foreach ($list AS $index)
            {
                if (! isset($this->compactable[$index])) continue; //index listed twice

                //selected parts
                $text = ! array_diff(array_map(fn($name) => CMS_AGENT_COMPACT_TOOL[$name] ?? "results",
                                               $this->compactable[$index] ?: [""]), $type);

                //compact selected parts
                $_text   = $text   ? $this->compact_content($index, $marker) : 0;
                $_binary = $binary ? $this->compact_binary($index, $marker)  : 0;
                if ($text && $binary)       unset($this->compactable[$index]);
                if (! $_text && ! $_binary) continue;

                $bytes += $_text + $_binary;
                $first ??= $index;
                $this->context_add($index, $overflow ? "compress_limit" :
                    (($text && $binary) ? "compress" : ($text ? "compress_text" : "compress_binary")));
            };

            //measured or estimated tokens
            if ($bytes) $freed += $value ?? (int)ceil($bytes / 4);
        };

        //clear reasoning after first compacted entry
        if (isset($first)) $this->context_compact_reasoning($first, $overflow ? $this->last_start_id : PHP_INT_MAX);

        return $freed;
    }

//--------------------------------------------------------------------------------------------------

    private function context_compact_reasoning($from,
                                               $to)
    {
        foreach (array_keys($this->message) AS $index)
        {
            if ($index <= $from) continue; //before range
            if ($index >= $to)   break;    //behind range
            if ($this->compact_reasoning($index)) $this->context_add($index, "compress_reasoning");
        };
    }

//--------------------------------------------------------------------------------------------------
//   MESSAGE
//--------------------------------------------------------------------------------------------------

    private function message_add($message,
                                 $type   = "message",
                                 $option = [])
    {
        $index = $this->context_add($message, $type, $option);
        if ($index === FALSE) return FALSE;

        //message not replayed
        if ($option["skip"] ?? FALSE) return TRUE;

        //append replayed message
        $this->message_append(
            $message,
            $type,
            (($option["from"] ?? NULL) === "system") ? -1 : $index, //system prompt first
            $option["tools"] ?? NULL,
            $option["attachment"] ?? NULL);

        return TRUE;
    }

//--------------------------------------------------------------------------------------------------

    private function message_append($message,
                                    $type,
                                    $index,
                                    $tools      = NULL,
                                    $attachment = NULL)
    {
        //provider-resolved tool call
        $resolved = (bool)array_filter((array)$tools, fn($entry) => isset($entry["result_path"]));

        //compactable entry
        if (($type === "result") || $resolved)
            $this->compactable[$index] = array_column((array)$tools, "name");

        $this->message[$index] = $message;
        if (! blank($attachment)) $this->message_file[$index] = $attachment;
    }

//--------------------------------------------------------------------------------------------------

    private function message_attachment_add(&$message,
                                            $info)
    {
        $list = $this->template["compact"]["list"] ?? "content";

        //add attachment section as text part
        if (is_array($message[$list] ?? NULL))
        {
            $text = self::attachment_text("", $info, $this->mcp_enabled);
            $message[$list][] = $this->shape_part([["type" => "text", "text" => $text]])[0];
            return;
        };

        //add attachment section to text value
        $message[$list] = self::attachment_text(
            $message[$list] ?? "", $info, $this->mcp_enabled,
            ($message["role"] ?? "") === "user"); //info only in user message
    }

//--------------------------------------------------------------------------------------------------

    private function compact_content($index,
                                     $marker = CMS_AGENT_COMPACT_TEXT)
    {
        //get path to content field
        $list = $this->template["compact"]["list"] ?? "content";
        $path = explode("/", (string)($this->template["compact"]["text"] ?? "content"));

        if (! isset($this->message[$index][$list])) return 0;

        $content = &$this->message[$index][$list];
        $freed   = 0;

        //process content blocks
        if (is_array($content))
            foreach ($content AS &$reference) $freed += $this->compact_text($reference, $path, $marker);
        else
            $freed += $this->compact_text($content, $path, $marker);

        return $freed;
    }

//--------------------------------------------------------------------------------------------------

    private function compact_text(&$data,
                                   $path,
                                   $marker)
    {
        //replace scalar value
        if (is_scalar($data))
        {
            $length  = strlen($marker);
            $_length = strlen((string)$data);
            if ($_length <= $length) return 0;

            $data = $marker;
            return $_length - $length;
        };

        if (blank($path) || ! is_array($data)) return 0; //value unreachable

        $key = array_shift($path);

        //compact elements
        if ($key === "*")
        {
            $freed = 0;
            foreach ($data AS &$item) $freed += $this->compact_text($item, $path, $marker);
            return $freed;
        };

        return isset($data[$key]) ? $this->compact_text($data[$key], $path, $marker) : 0;
    }

//--------------------------------------------------------------------------------------------------

    private function compact_binary($index,
                                    $marker = CMS_AGENT_COMPACT_TEXT)
    {
        //template settings
        $list  = $this->template["compact"]["list"] ?? "content";
        $base  = (string)($this->template["compact"]["binary"] ?? "");
        if (stre($base)) return 0; //no binary path

        $type  = self::template_binary_extract($this->template);
        $text  = $this->shape_part([["type" => "text", "text" => $marker]])[0];
        $size  = strlen(json_encode($text));
        $freed = 0;

        //part list paths
        $path = [$base];
        if (isset($this->template["result"]["message"]))
            $path = array_map(fn($block) => "$list/$block/$base", array_keys((array)($this->message[$index][$list] ?? [])));

        foreach ($path AS $_path)
        {
            foreach ((array)array_get_path($this->message[$index], $_path) AS $part => $data)
            {
                if (! is_array($data) || ! in_array($data["type"] ?? "", $type, TRUE)) continue; //no binary block

                //replace binary part
                $freed += strlen(json_encode($data)) - $size;
                array_set_path($this->message[$index], "$_path/$part", $text);
            };
        };

        return $freed;
    }

//--------------------------------------------------------------------------------------------------

    private function compact_reasoning($index)
    {
        $clear = $this->template["reasoning_clear"] ?? NULL;
        if (! is_array($clear))              return FALSE; //keep reasoning
        if (! isset($this->message[$index])) return FALSE; //message not replayed

        $key  = (array)($clear["key"]            ?? []);
        $list = (string)($clear["block"]["list"] ?? "");
        $type = (array)($clear["block"]["type"]  ?? []);

        //remove reasoning fields
        $message = array_diff_key($this->message[$index], array_flip($key));

        //remove reasoning blocks
        if (nstre($list) && is_array($message[$list] ?? NULL))
            $message[$list] = array_values(array_filter($message[$list],
                fn($part) => ! (is_array($part) && in_array($part["type"] ?? "", $type, TRUE))));

        //nothing removed or no content left
        if (($message === $this->message[$index]) || (count(array_filter($message, fn($value) => ! blank($value))) < 2))
            return FALSE;

        $this->message[$index] = $message;
        return TRUE;
    }

//--------------------------------------------------------------------------------------------------

    private function generate_user_prompt($message,
                                          $user)
    {
        //extract info
        [$text, $info] = self::info_extract($message) + [1 => ""];

        //shape user message without info or sender
        if (! $this->text_enabled)
            return $this->replace_placeholder(
                $this->template["user"],
                ["text" => self::info_append($text)] + $this->option);

        $list = nstre($info) ? [$info] : [];

        //add call time
        if (nstre($this->option["action"] ?? ""))
            $list[] = "Current time: " . permission_get_time($this->user);

        //add follow-up id
        if (nstre($this->option["followup_id"] ?? ""))
            $list[] = "Your answer is returned automatically. For follow-ups, " .
                      "`call` the caller with `id` `" . $this->option["followup_id"] . "`.";

        //add memory mnemonic suggestion
        if ($this->mcp_enabled && cms_load("memory"))
        {
            $mnemonic = (new memory($this->user))->mnemonic_suggest($text);

            if ($mnemonic) $list[] = "Suggested **memory mnemonics**: `" .
                                     self::info_stripchar(implode("` · `", $mnemonic)) . "`";
        };

        //append info
        $message = self::info_append($text, implode("\n\n", $list));

        //add sender
        if (($user !== NULL) && nstreq($user, $this->user))
        {
            $action  = $this->option["action"] ?? "";
            $message = "`$user` (" . permission_get_name($user, "no name") . ")" .
                       (nstre($action) ? " $action" : "") . ": $message";
        };

        //shape user message
        return $this->replace_placeholder(
            $this->template["user"], ["text" => $message] + $this->option);
    }

//--------------------------------------------------------------------------------------------------

    private function shape_part($list)
    {
        $array = [];
        foreach ($list AS $part)
        {
            //raw block
            if ($part["type"] === "raw")
            {
                $array[] = $part["block"];
                continue;
            };

            //text block
            $block = $this->template["result"]["part"]["text"];

            //binary block
            foreach ($this->binary_type AS $entry)
            {
                if (($part["type"] === "binary") && preg_match($entry["mime"], $part["mime"]))
                {
                    $block = $entry["block"];
                    break;
                };
            };

            //mime subtype
            $part["subtype"] = preg_replace("/^x-/", "", substr((string)strstr((string)($part["mime"] ?? ""), "/"), 1));

            //replace placeholders
            $array[] = $this->replace_placeholder($block, $part);
        };

        return $array;
    }

//--------------------------------------------------------------------------------------------------

    static function extract_text($data,
                                 $path)
    {
        if (stre($path)) return is_scalar($data) ? (string)$data : "";

        $value = array_get_path($data, $path);

        //single value
        if (strpos($path, "*") === FALSE)
        {
            if (! is_array($value)) return is_scalar($value) ? (string)$value : "";

            //join content parts
            $text = [];
            foreach ($value AS $part)
            {
                if (is_array($part))
                    $text[] = is_scalar($part["text"] ?? NULL) ? (string)$part["text"] :
                              "[" . ($part["type"] ?? "binary") . "]";
            };

            return implode("\n", $text);
        };

        //join resolved path of every element
        return implode("\n", array_filter((array)$value, fn($_value) => is_scalar($_value) && nstre($_value)));
    }

//--------------------------------------------------------------------------------------------------
//   ATTACHMENT
//--------------------------------------------------------------------------------------------------

    function attach($list)
    {
        //store or reference attachments
        foreach ($list AS [$source, $name])
        {
            $flag = str_starts_with($source, "context:") ?
                    $this->attach_reference($source, $name) :
                    $this->attach_upload($source, $name);
            if ($flag) continue;

            //rollback
            $this->detach();
            $this->error = "Storing attachment `$name` failed.";
            return FALSE;
        };

        return TRUE;
    }

//--------------------------------------------------------------------------------------------------

    function attach_upload($file,
                           $name)
    {
        if (nstre($this->error)) return FALSE; //error

        //store attachment
        $dir      = $this->data_path . $this->id . "/";
        $filename = self::attachment_unique($dir, $name);
        $path     = $dir . encode_filename($filename);
        if (! mkpath($dir) || ! move_uploaded_file($file, $path)) //failed
        {
            //rollback
            $this->detach();
            return FALSE;
        };

        $this->attachment[basename($path)] = $this->attachment_info($filename, $name);
        return TRUE;
    }

//--------------------------------------------------------------------------------------------------

    function attach_reference($uri,
                              $name)
    {
        if (nstre($this->error)) return FALSE; //error

        //verify attachment
        if (
             (($file = $this->attachment_file($uri)) === FALSE)
             ||
             ! is_file($this->attachment_path($file))
           )
        {
            //attachment not found
            $this->error = "Attachment `$uri` not found.";
            return FALSE;
        };

        //store reference
        $this->reference[$uri] = $this->attachment_info($file, $name);
        return TRUE;
    }

//--------------------------------------------------------------------------------------------------

    function detach()
    {
        $dir = $this->data_path . $this->id . "/";

        //remove pending attachments
        foreach (array_keys($this->attachment) AS $file)
            if (is_file($dir . $file)) unlink($dir . $file);

        $this->attachment = [];

        //remove empty folder
        if (is_dir($dir) && ! array_diff(scandir($dir), [".", ".."])) rmdir($dir);
    }

//--------------------------------------------------------------------------------------------------

    private function attachment_inline($list)
    {
        if (! $this->binary_type) return $list;

        //last user message
        $index = array_key_last(array_filter($list, fn($entry) => ($entry["role"] ?? "") === "user"));
        if ($index === NULL) return $list;

        //text and attachments of last user message
        $text = [self::extract_text($list[$index], $this->template["text"]["user"] ?? ""),
                 ...($this->message_file[$index] ?? [])];

        //collect binary parts
        $part = [];
        preg_match_all("/context:[^`<>()\[\]\s]+/",
                       self::info_stripchar(implode("\n", $text), "\n"), $match);
        foreach ($match[0] AS $uri)
        {
            //file of this conversation
            if (($file = $this->attachment_file($uri)) === FALSE) continue;

            //supported type
            $mime = get_mime_type($file);
            if (! array_filter($this->binary_type, fn($type) => preg_match($type["mime"], $mime))) continue;

            //binary part
            if (($data = read_file($this->attachment_path($file))) === FALSE) continue; //unreadable
            $part[$file] = ["type" => "binary",
                            "uri"  => $uri,
                            "mime" => $mime,
                            "data" => base64_encode($data)];
        };

        if (! $part) return $list;

        //add files as parts of user message
        $field = $this->template["compact"]["list"] ?? "content";
        $block = $list[$index][$field] ?? "";
        if (! is_array($block)) $block = $this->shape_part([["type" => "text", "text" => $block]]);
        $list[$index][$field] = array_merge($block, $this->shape_part($part));

        return $list;
    }

//--------------------------------------------------------------------------------------------------

    private function attachment_extract(&$reply)
    {
        if (! $this->binary->list) return [];

        //remove file markers from reply
        if (is_array($reply)) $reply = $this->binary->marker_remove($reply);

        //describe files
        $info = [];
        foreach ($this->binary->list AS $entry)
        {
            $file   = basename($entry["path"]);
            $info[] = $this->attachment_info($file, $file);
        };

        return $info;
    }

//--------------------------------------------------------------------------------------------------

    static function attachment_text($text,
                                    $info,
                                    $mcp_enabled     = TRUE,
                                    $info_extract    = TRUE)
    {
        //text with attachment section in front of info
        $array = $info_extract ? self::info_extract($text) : [$text];
        return (nstre($array[0]) ? "$array[0]\n\n---\n\n" : "") .
               "### Attachments\n\n* " . implode("\n* ", $info) .
               ($mcp_enabled ? "\n\nUse `resources_read` to retrieve." : "") .
               (isset($array[1]) ? CMS_AGENT_INFO_SEPARATOR . $array[1] : "");
    }

//--------------------------------------------------------------------------------------------------

    static function attachment_reference($info)
    {
        //file address and name by attachment line
        $list = [];
        foreach ($info AS $value)
        {
            if (preg_match("/^\[((?:\\\\.|[^\\\\\]])*)\]\((context:[^)\s]+)\)/", $value, $match))
                $list[$match[2]] = preg_replace("/\\\\(.)/", "$1", $match[1]);
        };

        return $list;
    }

//--------------------------------------------------------------------------------------------------

    private function attachment_info($file,
                                     $name)
    {
        //link text
        $name = strtr(self::info_stripchar($name),
                      ["\\" => "\\\\", "[" => "\\[", "]" => "\\]", "\r" => " ", "\n" => " "]);

        return "[$name](" . $this->attachment_uri($file) . ") " .
               "(" . get_mime_type($file) . ", " .
               format_bytesize(file_size($this->attachment_path($file))) . ")";
    }

//--------------------------------------------------------------------------------------------------

    private function attachment_uri($file)
    {
        return "context:" . $this->owner . "/" . $this->id . "/" . rawurlencode($file);
    }

//--------------------------------------------------------------------------------------------------

    private function attachment_file($uri)
    {
        if (
             preg_match("/^context:([^\/]+)\/([^\/]+)\/([^\/]+)$/D", $uri, $match)
             &&
             ($match[1] === $this->owner) && ($match[2] === $this->id)
           )
            return rawurldecode($match[3]);

        return FALSE;
    }

//--------------------------------------------------------------------------------------------------

    private function attachment_path($file)
    {
        return $this->data_path . $this->id . "/" . encode_filename($file);
    }

//--------------------------------------------------------------------------------------------------

    static function attachment_unique($dir,
                                      $name)
    {
        //file name without path
        $file = basename($name);
        if (in_array($file, ["", ".", ".."], TRUE)) $file = "attachment";

        //number until unused in folder
        $base      = file_name($file);
        $extension = substr($file, strlen($base));
        for ($i = 1; file_exists($dir . encode_filename($file)); $i++) $file = "$base-$i$extension";

        return $file;
    }

//--------------------------------------------------------------------------------------------------
//   RUN
//--------------------------------------------------------------------------------------------------

    private function run_queue($message    = NULL,
                               $user       = NULL,
                               $attachment = NULL)
    {
        $key  = "agent.run." . $this->daemon_key();
        $flag = cms_daemon(
            "if (! cms_load(\"agent\")) return;\n" .
            "\$agent = new agent(" .     var_export($this->user, TRUE) . ", " .
                                         var_export($this->owner, TRUE) . ", " .
                                         var_export($this->id, TRUE) . ", " .
                                         var_export($this->option_raw, TRUE) . ");\n" .
            "if (nstre(\$agent->error)) return;\n" .
            "\$agent->resume_count = " . var_export($this->resume_count, TRUE) . " + \$attempt - 1;\n" .
            "\$agent->run_start(" .      var_export($message, TRUE) . ", " .
                                         var_export($user, TRUE) . ", " .
                                         var_export($attachment, TRUE) . ");",
            $key,
            0,
            "Agent " .   permission_get_name($this->user) . " (" . $this->user . ") " .
            "running " . $this->id);

        if ($flag)             return TRUE;  //daemon task created
        if ($message !== NULL) return FALSE; //new task creation failed

        //resumed run
        return cms_daemon_exists($key);
    }

//--------------------------------------------------------------------------------------------------

    function run_start($message    = NULL,
                       $user       = NULL,
                       $attachment = NULL)
    {
        if (nstre($this->error)) return FALSE; //error

        //handle timeout
        register_shutdown_function(fn() => $this->run_shutdown($message, $user, $attachment));

//..................................................................................................

        //prepare run

        //restore run
        if (! $this->context_restore()) return $this->run_stop("Context corrupted.", TRUE);

        //answer aborted tool calls
        if (! $this->mcp_abort()) return $this->run_stop("I/O error.", TRUE);

        //resume limit exceeded
        if ($this->resume_count >= CMS_AGENT_RESUME_LIMIT)
            return $this->run_stop("Process was killed repeatedly.", TRUE);

        //initialize mcp
        if ($this->mcp_enabled)
        {
            //create authorization token
            $token = $this->token_issue();
            if ($token === FALSE) return $this->run_stop("Cannot issue token.", TRUE);
            $this->option["mcp_token"] = $token;

            //provider executes mcp
            if (isset($this->template["server"]) && ! ($this->option["internal"] ?? FALSE))
                $this->option["server"] = [];

            $this->mcp_server_init();

            //pwnc executes mcp
            if (! isset($this->option["server"]) && ! $this->mcp_client_init())
                return $this->run_stop($this->mcp_local->error ?? "Internal error.", TRUE);
        };

        //no new or existing context
        $new = ! array_diff_key($this->message, [-1 => NULL]);
        if ($new && stre($message) && ! $attachment) return $this->run_stop("No context.");

        //seed run
        if (! $this->system_prompt)
        {
            //retrieve system prompt
            if ($this->mcp_enabled)
            {
                //initialize mcp client
                if (! $this->mcp_client_init(FALSE))
                    return $this->run_stop($this->mcp_local->error ?? "Internal error.", TRUE);

                //retrieve system prompt via mcp
                $reply = $this->mcp_local->tools_call("readme_first", []);
                if (($reply === FALSE) || ($reply["isError"] ?? FALSE))
                    return $this->run_stop($reply ? mcp_client::to_content($reply) :
                                                    $this->mcp_local->error,
                                           TRUE);

                //system prompt
                $this->option["system"] = mcp_client::to_content($reply);
            }

            //instruction only
            else
            {
                $this->option["system"] = permission::instruction($this->user);
            };

            //store system prompt
            $flag = TRUE;
            if (nstre($this->option["system"] ?? ""))
            {
                if (isset($this->template["system"]))
                    $flag = $this->message_add($this->replace_placeholder(
                        $this->template["system"], $this->option), "message", ["from" => "system"]);
                else
                    $flag = $this->context_add($this->option["system"], "system") !== FALSE;
            };

            //store mcp endpoint
            if ($flag && $this->mcp_enabled)
                $flag = $this->context_add(["url"  => $this->option["mcp_url"],
                                            "name" => $this->option["mcp_name"]],
                                           "mcp") !== FALSE;

            if (! $flag) return $this->run_stop("I/O error.", TRUE);
        };

        //user message of new context
        if ($new && ! $this->message_add($this->generate_user_prompt($message, $user), "message",
                                         ["from"       => ($user === NULL) ? NULL : "user.$user",
                                          "attachment" => $attachment]))
            return $this->run_stop("I/O error.", TRUE);

        //clear reasoning of completed turns after cache expiry
        if ((time() - $this->last_reply_time) > CMS_AGENT_CACHE_TTL)
            $this->context_compact_reasoning(-1, $this->last_start_id);

//..................................................................................................

        //run loop

        $compact_count = 0;
        $retry_count   = 0;
        $empty_count   = 0;
        $stripped      = [];
        $rejected      = FALSE;
        $resume        = FALSE;

        for ($n = 0; $n < $this->request_limit; $n++)
        {
            if (! $resume) //no reply pending
            {
                //adopt entries of turn callback
                $adopted = $this->queue_adopt();
                $this->queue->close(); //close turn queue
                if ($adopted === NULL) return $this->run_stop("I/O error.", TRUE);
            };

            //import new messages
            if (! $this->context_import()) return $this->run_stop("Context corrupted.", TRUE);

            //check for interrupt signal
            if ($this->run_interrupted()) return $this->run_stop("Run interrupted.");

            //refresh remote servers
            if ($n && $this->mcp_enabled) $this->mcp_server_init();

            //send request
            $response = $this->send_request();
            if ($response === FALSE)
                return $this->run_stop("Connection error: " . $this->request_error . ".", TRUE);

            //files of response not stored
            if ($this->binary->error) return $this->run_stop("I/O error.", TRUE);

            //context window overflow
            if (($overflow = $this->context_overflow($response)) !== FALSE)
            {
                //compact context
                if ($this->context_compact(NULL, ++$compact_count) === NULL)
                    return $this->run_stop("Context limit exceeded: $overflow", TRUE);

                $n--;
                continue;
            };

            //resolve named values
            $value = array_map(fn($path) => array_get_path($response, $path), $this->template["value"]);

            //check for error
            $error = $value["error"] ?? NULL;
            if (is_scalar($error) && nstre($error))
            {
                //check retry count
                if ($retry_count < CMS_AGENT_RETRY_LIMIT)
                {
                    //transient failure
                    $pattern ??= $this->template["retry"] ?? "";
                    if (nstre($pattern) && preg_match($pattern, $error))
                    {
                        $retry_count++;
                        sleep($this->retry_delay);

                        $n--;
                        continue;
                    };
                };

                //retry without binary parts
                if (! $rejected)
                {
                    foreach (array_keys($this->compactable) AS $index)
                    {
                        if ($this->compact_binary($index, CMS_AGENT_REJECT_TEXT) > 0) $stripped[] = $index;
                    };

                    if ($stripped)
                    {
                        $rejected = TRUE;

                        $n--;
                        continue;
                    };
                };

                return $this->run_stop((string)$error, TRUE);
            };

            $retry_count = 0; //reset

            //record removed binary parts
            foreach ($stripped AS $index) $this->context_add($index, "reject");
            $stripped = [];
            $rejected = FALSE;

            //translate reply reason into action
            $reason = (string)($value["reason"] ?? "");
            $action = $this->template["action"][$reason] ?? NULL;
            if ($action === NULL)
            {
                return $this->run_stop(
                    "Invalid response: " .
                    (nstre($reason) ? "unknown reason `$reason`" : "no finish reason") . ".",
                    TRUE);
            };

            //prefill rejects trailing whitespace
            if (($this->template["prefill"] ?? FALSE) && is_scalar($value["reply"] ?? NULL) && nstre($value["reply"]))
                $value["reply"] = rtrim($value["reply"]);

            //detach binary files from reply
            $attachment = $this->attachment_extract($value["reply"]);

            //shape reply into assistant message
            $message = $this->replace_placeholder($this->template["assistant"], $value);
            if (! is_array($message) || blank($message))
                return $this->run_stop("Invalid response: no assistant message.", TRUE);

            //attach files of reply
            $attachment       = array_merge($attachment, array_values($this->reply_file));
            $this->reply_file = [];

            //collect tool call metadata for context display
            $server    = $this->template["server"]        ?? NULL;
            $call      = $this->template["call"]          ?? [];
            $call_path = $this->template["value"]["call"] ?? "";
            $tools     = [];

            //index result blocks by call id
            $result = [];
            if ($server !== NULL)
            {
                foreach ((array)($value["call"] ?? []) AS $index => $block)
                {
                    if (($block["type"] ?? "") !== ($server["result"]["type"] ?? "")) continue; //no tool result
                    $result[array_get_path($block, $server["result"]["id"] ?? "")] = $index;
                };
            };

            //pair tool calls with corresponding results
            foreach ((array)($value["call"] ?? []) AS $block)
            {
                $name = array_get_path($block, $call["name"] ?? ""); //tool name
                if (stre($name)) continue;                           //no tool call

                //build entry
                $entry = ["id" => array_get_path($block, $call["id"] ?? ""), "name" => $name];
                if (($block["type"] ?? "") === ($server["call"] ?? NULL)) $entry["server"] = TRUE; //provider executes call

                //tool input
                $argument      = array_get_path($block, $call["argument"] ?? "");
                $input         = is_string($argument) ? json_decode($argument, TRUE) : $argument;
                $entry["hash"] = self::hash($argument, $name);

                if ($argument !== NULL)
                {
                    $display = is_array($input) ? $input : [$argument];

                    //measure size
                    $entry["input_size"] = strlen(is_string($argument) ? $argument : json_encode($argument, CMS_AGENT_JSON_FLAG));

                    //truncate string values
                    array_walk_recursive($display, fn(&$v) =>
                        $v = is_string($v) ? strabridge($v, CMS_AGENT_TOOL_INPUT_LIMIT, TRUE) : $v);

                    //stored as displayed
                    $entry["input"] = json_encode($display ?: (object)[], CMS_AGENT_JSON_FLAG | JSON_PRETTY_PRINT);
                };

                if (

                //matching result found
                     (($index = $result[$entry["id"]] ?? NULL) !== NULL)
                     &&

                //call already executed
                     (($block["type"] ?? "") === ($server["call"] ?? ""))
                   )
                {
                    $entry["result_path"] = "$call_path/$index";                //path to result
                    $entry["text_path"]   = $server["result"]["content"] ?? ""; //path to text within result
                    $entry["error"]       = (bool)array_get_path(
                        $value["call"][$index], $server["result"]["error"] ?? "");

                    //task completed
                    if (! $entry["error"] && ($name === "task_completed"))
                    {
                        $this->task_summary = is_scalar($input["summary"] ?? NULL) ? (string)$input["summary"] : "";
                        $this->task_compact = $input["compact"] ?? [];
                    };
                };

                $tools[] = $entry; //collect
            };

            //extract reasoning
            $reasoning_path = $this->template["text"]["reasoning"] ?? NULL;
            $reasoning      = nstre($reasoning_path) ? self::extract_text($message, $reasoning_path) : "";

            //remove reasoning from message
            if (nstre($reasoning) && ! ($this->template["reasoning_replay"] ?? FALSE))
                unset($message[explode("/", $reasoning_path, 2)[0]]);

            //increase usage values
            $usage = [];
            foreach (($this->template["usage"] ?? []) AS $key => $path)
            {
                foreach ((array)$path AS $_path)
                {
                    $_value = array_get_path($response, $_path);
                    if (is_numeric($_value)) $usage[$key] = ($usage[$key] ?? 0) + (int)$_value;
                };
            };

            //provider counts cache as input
            if (isset($usage["input"]) && ($this->template["cache_in_input"] ?? FALSE))
                $usage["input"] -= $usage["cache"] ?? 0;

            //accumulate
            foreach ($usage AS $key => $number)
                $this->usage_total[$key] = ($this->usage_total[$key] ?? 0) + $number;

            //count empty replies in a row
            $empty       = ($action === "resume") && ! $tools && ! $attachment &&
                           stre(self::extract_text($message, $this->template["text"]["assistant"] ?? ""));
            $empty_count = $empty ? $empty_count + 1 : 0;

            //store message
            if (! $this->message_add($message, "message",
                                     ["from"       => "user." . $this->user,
                                      "tools"      => $tools,
                                      "reasoning"  => $reasoning,
                                      "usage"      => $usage,
                                      "attachment" => $attachment,
                                      "skip"       => $empty]))
                return $this->run_stop("I/O error.", TRUE);

            //record completed task
            if (isset($this->task_summary)) $this->evaluate_task();

            //process action
            switch ($action)
            {
            case "stop":
            case "tool":

                //index calls answered by provider
                $list = array_column(array_filter($tools, fn($entry) => isset($entry["result_path"])), "id");

                //execute tool call
                $flag = $this->mcp_execute($value["call"] ?? [], $list);
                if (! $this->context_import()) return $this->run_stop("Context corrupted.", TRUE);
                $resume = FALSE;

                if (! $flag)
                {
                    //compact context after reply
                    if ($this->task_compact && ($action === "stop"))
                    {
                        $this->context_compact($this->task_compact);
                        $this->task_compact = [];
                    };

                    $result = $this->run_stop((string)$value["reason"], $action === "tool", FALSE, $action === "stop");
                    if ($result !== NULL) return $result;
                    continue 2; //queue consumed
                };
                break;

            case "resume":

                //empty replies exceed limit
                if ($empty_count >= CMS_AGENT_EMPTY_LIMIT)
                    return $this->run_stop(
                        "Output limit reached without reply " . CMS_AGENT_EMPTY_LIMIT . " times: " .
                        "`$reason`. Increase max_tokens.",
                        TRUE);

                //answer incomplete tool calls
                if (! $this->context_import() || ! $this->mcp_abort(FALSE))
                    return $this->run_stop("I/O error.", TRUE);

                $resume = TRUE;
                continue 2;
            };

            $compact_count = 0; //reset
        };

        return $this->run_stop("Request limit exceeded.", TRUE);
    }

//--------------------------------------------------------------------------------------------------

    private function run_stop($finish_reason,
                              $error = FALSE,
                              $crash = FALSE,
                              $close = FALSE)
    {
        $this->finish_reason = nstre($finish_reason) ? $finish_reason : "Unknown error.";

        //delete
        $key  = $this->daemon_key();
        $flag = FALSE;
        if (cms_flag_get("agent.delete.$key")) //delete context
        {
            $flag = self::context_delete($this->data_path, $this->id, $key, $this->user, $this->id);
        }

        else
        {
            //read turn queue
            $turn = $crash ? NULL : $this->queue->turn_get();
            if ($turn === FALSE) { $this->queue->clear(); $turn = NULL; }; //corrupted

            //adopt entries of turn callback
            if ($close && $this->queue_adopt())
            {
                $this->queue->close(); //close turn queue
                $this->finish_reason = "";
                return NULL; //continue run
            };

            //write finish reason
            $index = $this->context_add(["reason" => $this->finish_reason, "error" => $error], "stop");

            //callback of finished turn
            $callback = $turn["callback"] ?? NULL;

            //close turn and open turn of next queued callback
            if (! $crash)
            {
                //read turn queue again
                $turn = $this->queue->turn_get();

                //queued entries
                if (is_array($turn) && $turn["entry"])
                {
                    //open turn of next callback and adopt its entries
                    if ($this->queue->turn_open($turn["entry"][0]["callback"])) $this->queue_adopt();
                }

                //no queued entry
                else
                {
                    $this->queue->clear();
                };
            };

            $this->queue->close(); //close turn queue

            //touch attachments
            $dir = $this->data_path . $this->id . "/";
            foreach (is_dir($dir) ? array_diff(scandir($dir), [".", ".."]) : [] AS $file) touch($dir . $file);

            //deliver final message to caller
            if (! $crash)
            {
                $this->evaluate_task();

                //retrieve last text and attachments of run
                $text = NULL;
                $info = [];
                for ($data = end($this->message); $data !== FALSE; $data = prev($this->message))
                {
                    if (key($this->message) <= $this->last_stop_id) break; //previous turn
                    if (($data["role"] ?? "") !== "assistant")      continue;
                    $info   = array_merge($this->message_file[key($this->message)] ?? [], $info);
                    $_text  = self::extract_text($data, $this->template["text"]["assistant"] ?? "");
                    $text ??= nstre($_text) ? $_text : NULL;
                };

                //text with attachment section
                $text = $info ? self::attachment_text((string)$text, $info, TRUE, FALSE) : (string)$text;

                self::answer_call(
                    $callback,
                    $this->user,
                    $this->id,
                    $text,
                    $error,
                    $this->finish_reason);

                //own closing stop
                $this->last_stop_id = $index;
            };
        };

        $this->token_revoke();

        return $flag;
    }

//--------------------------------------------------------------------------------------------------

    private function run_interrupted()
    {
        if ($this->interrupted) return TRUE;

        $key = "agent.interrupt." . $this->daemon_key();
        if (! cms_flag_get($key)) return FALSE;

        cms_flag_del($key);
        return $this->interrupted = TRUE;
    }

//--------------------------------------------------------------------------------------------------

    private function run_shutdown($message    = NULL,
                                  $user       = NULL,
                                  $attachment = NULL)
    {
        $key = $this->daemon_key();

        //killed
        if (! nstre($this->finish_reason))
        {
            if ($this->run_stop("Process was killed.", TRUE, TRUE)) return; //deleted

            //resume after crash
            if (++$this->resume_count < CMS_AGENT_RESUME_LIMIT)
            {
                //conversation started -> resume without message
                if (array_diff_key($this->message, [-1 => NULL])) $message = $user = $attachment = NULL;

                $this->run_queue($message, $user, $attachment);
                return;
            };

            $this->run_stop("Process was killed repeatedly.", TRUE); //resume limit exceeded
        };

        //delete signal after last stop
        if (cms_flag_get("agent.delete.$key") &&
            self::context_delete($this->data_path, $this->id, $key, $this->user, $this->id)) return;

        //clear interrupt signal
        cms_flag_del("agent.interrupt.$key");

        //last foreign entry and own stop
        $last = $this->last_foreign_id;
        $stop = $this->last_stop_id;

        //queue run for unanswered foreign entry
        $this->resume_count = 0; //reset
        if (

        //context valid
             $this->context_import()
             &&

        //foreign entry unsent or after later stop
             ($this->last_foreign_id > (($this->last_stop_id === $stop) ? $last : $this->last_stop_id))
             &&

        //create daemon task
             $this->run_queue()
           )
            cms_daemon_run(); //start daemon
    }

//--------------------------------------------------------------------------------------------------

    private function send_request()
    {
        //load libraries
        foreach (["http", "json_extract"] AS $library)
        {
            if (cms_load($library)) continue;

            $this->error         = "Internal error.";
            $this->request_error = "$library library unavailable";
            return FALSE;
        };

        //message list with attachment sections
        $message = $this->message;
        if ($this->text_enabled)
        {
            foreach ($this->message_file AS $index => $info)
                $this->message_attachment_add($message[$index], $info);
        };

        //inline attachments of last turn
        if (! $this->mcp_enabled) $message = $this->attachment_inline($message); //no resource access
        $message = array_values($message);

        //placeholder values
        $value            = $this->option;
        $value["message"] = $message;
        $value["tool"]    = $this->tool_list;

        //build request
        $url     = $this->replace_placeholder($this->template["url"], $value);
        $request = $this->replace_placeholder($this->template["request"], $value);
        $request = array_diff_key($request, array_flip($this->capability)); //remove unsupported/disabled
        $body    = json_encode($request, CMS_AGENT_JSON_FLAG);

        if ($body === FALSE) //malformed
        {
            $this->request_error = "request body malformed (" . json_last_error_msg() . ")";
            $this->context_add(["url" => $url, "error" => json_last_error_msg()], "request");
            return FALSE;
        };

        $this->request_size = strlen($body);

        //remove message list
        if (($key = array_search($message, $request, TRUE)) !== FALSE)
            $request[$key] = CMS_AGENT_OMITTED_TEXT;

        //mcp servers without tokens
        $key = isset($this->option["server"]) ? array_search($this->option["server"], $request, TRUE) : FALSE;
        if ($key !== FALSE) $request[$key] = $this->mcp_masked;

        //remove previous entries
        $diff = array_filter($request,
                             fn($_value, $key) => ($this->request_prev[$key] ?? NULL) !== $_value,
                             ARRAY_FILTER_USE_BOTH);

        //store for next diff check
        $this->request_prev = $request;

        //write context
        $this->context_add(["url" => $url, "body" => $diff], "request");

        //extend script time limit
        set_time_limit($this->request_timeout + 60);

        //send request
        $hfile = http_fopen(
            $url,
            NULL,
            $header,
            ["method"        => "POST",
             "header"        => $this->replace_placeholder($this->template["header"], $value),
             "body"          => $body,
             "timeout_total" => $this->request_timeout,
             "timeout_chunk" => $this->request_timeout,
             "limit"         => CMS_AGENT_RESPONSE_LIMIT,
             "verify"        => TRUE]);

        //receive response and extract files
        $reply = FALSE;
        if (($hfile !== FALSE) && (($temp = tempnam(sys_get_temp_dir(), "agent")) !== FALSE))
        {
            $hfile_target = fopen($temp, "wb");
            $size         = http_fetch_data($hfile, $_error, $hfile_target);
            fclose($hfile_target);

            if ($size !== FALSE)
                $reply = json_extract($temp, $this->data_path . $this->id . "/", $this->binary);

            unlink($temp);
        };

        if ($reply === FALSE) //no response
        {
            $this->context_add("no response", "response");
            $this->request_error = "no usable response within " . $this->request_timeout . " s";
            return FALSE;
        };

        //decode response
        $json = json_decode($reply, TRUE);
        if (! is_array($json)) //no object
        {
            $this->context_add($reply, "response");
            $this->request_error = "response is not a JSON object";
            return FALSE;
        };

        //log response with file addresses
        $logged = $json;
        array_walk_recursive($logged, function(&$data)
        {
            if (($index = $this->binary->marker_index($data)) !== NULL)
                $data = $this->attachment_uri(basename($this->binary->list[$index]["path"]));
        });

        $this->context_add($logged, "response");
        return $json;
    }

//--------------------------------------------------------------------------------------------------

    static function answer_call($callback,
                                $user,
                                $id,
                                $text,
                                $error         = FALSE,
                                $finish_reason = "",
                                $attachment    = [])
    {
        //local caller via synthetic tool result
        if (is_array($callback))
        {
            $agent = new agent($callback["user"], $callback["owner"], $callback["id"]);

            //caller conversation exists and attachments are stored
            if (stre($agent->error) && $agent->context_exists() && $agent->attach($attachment))
            {
                //text with attachment
                if ($info = array_values($agent->attachment + $agent->reference))
                    $text = self::attachment_text($text, $info, $agent->mcp_enabled, FALSE);

                //empty reply
                if (! $error && stre($text))
                {
                    $error = TRUE;
                    $finish_reason .= " (no reply)";
                };

                $name = permission_get_name($user, "no name");
                $time = permission_get_time($callback["user"]);
                $text = self::info_append("`$user` ($name) " . ($error ?
                        "could not answer your call at $time:\n\n$finish_reason" :
                        "answers your call at $time:\n\n$text"));

                return $agent->mcp_generate(
                    "call_reply",
                    $text,
                    ["target" => "user.$user",
                     "id"     => $id],
                    $error);
            };
        }

        //store reply in memory region of external caller
        elseif (is_string($callback) && cms_load("memory"))
        {
            return (bool)(new memory($user))->add(
                "user.$callback",
                ["mnemonic"    => "callback",
                 "description" => "`$id`",
                 "content"     => ($error || stre($text)) ? "$finish_reason (no reply)" : $text,
                 "followup"    => time()],
                TRUE);
        };

        return FALSE;
    }

//--------------------------------------------------------------------------------------------------
//   MCP
//--------------------------------------------------------------------------------------------------

    private function mcp_client_init($list_tools = TRUE)
    {
        if ($this->mcp_local !== NULL) return TRUE;  //already initialized
        if (! cms_load("mcp_client"))   return FALSE; //internal error

        $this->mcp_local = new mcp_client(
            $this->option["mcp_url"],
            $this->option["mcp_token"],
            ["timeout_total" => $this->request_timeout,
             "timeout_chunk" => $this->request_timeout,
             "cache_key"     => "user." . $this->user]);

        $list = $this->mcp_local->tools_list();
        if ($list === FALSE) return FALSE;

        //external servers
        if ($list_tools)
        {
            foreach (array_keys($this->mcp_client) AS $id)
            {
                //retrieve tool list
                $_list = $this->mcp_request($id, fn($client) => $client->tools_list());
                if ($_list === FALSE) continue;

                //update tool count and size
                $this->mcp_registry->measure($id, $_list);

                //convert to provider compatible tool names
                foreach ($_list AS $tool)
                {
                    $name   = preg_replace("/[^-0-9A-Z_a-z]/", "_", $id . "__" . $tool["name"]);
                    $list[] = ["server" => $id,
                               "call"   => $tool["name"],
                               "name"   => substr($name, 0, 64)] +
                              $tool;
                };
            };
        };

        foreach ($list AS $tool)
        {
            //local inspect tool
            if (($tool["name"] === "inspect_data") && ! isset($tool["server"]))
            {
                if (! $this->inspect_type) continue; //no inspect type

                //describe inspect types
                $tool["description"] .= "\n\nBlock types:\n" . implode("\n", array_map(
                    fn($entry) => "* `" . $entry["type"] . "`: " . ($entry["description"] ?? ""), $this->inspect_type));

                //declare block types
                $schema = &$tool["schema"]["properties"]["block"];
                $schema["properties"]["type"]["enum"] = array_column($this->inspect_type, "type");

                //declare block fields
                $schema["additionalProperties"] = TRUE; //open block
                foreach ($this->inspect_type AS $entry)
                {
                    //field names of address and default paths
                    $field = array_map("basename", array_filter(
                        [$entry["address"] ?? "", ...array_keys($entry["default"] ?? [])]));
                    if (! $field) continue; //no field

                    //declare type object
                    $schema["properties"][$entry["type"]] =
                        ["type"                 => "object",
                         "additionalProperties" => TRUE, //open object
                         "properties"           => array_fill_keys($field, ["type" => "string"])];
                };
            };

            //resolve tool name collision
            $name = $tool["name"];
            for ($i = 2; isset($this->mcp_tool_list[$name]); $i++)
                $name = substr($tool["name"], 0, 64 - strlen("_$i")) . "_$i";
            $tool["name"] = $name;

            //collect tool by name
            $this->mcp_tool_list[$tool["name"]] = $tool;

            //collect for tool declaration
            if ($list_tools) $this->tool_list[] = $this->replace_placeholder($this->template["tool"], $tool);
        };

        return TRUE;
    }

//--------------------------------------------------------------------------------------------------

    private function mcp_execute($call,
                                 $resolved = [])
    {
        $path   = $this->template["call"];
        $result = $this->template["result"];
        $accept = array_column($this->binary_type, "mime");
        $parts  = ($accept || $this->inspect_type) ? $result["part"] : [];
        $block  = [];
        $list   = [];
        $batch  = [];
        $attach = [];

        foreach ((array)$call AS $value)
        {
            $name = array_get_path($value, $path["name"] ?? "");
            if (stre($name)) continue; //no tool call

            $id = array_get_path($value, $path["id"] ?? "");
            if (in_array($id, $resolved, TRUE)) continue; //answered by provider

            $argument    = NULL;
            $error       = TRUE;
            $interrupted = FALSE;

            //check for interrupt signal
            if ($this->run_interrupted())
            {
                $content     = "Interrupted.";
                $interrupted = TRUE;
            }

            //process tool call
            elseif ($this->mcp_client_init(FALSE))
            {
                $argument = array_get_path($value, $path["argument"] ?? "");
                $hash     = self::hash($argument, $name);
                $error    = FALSE;

                //decode json string argument
                if (is_string($argument))
                {
                    $argument = json_decode($argument, TRUE);

                    //no json object
                    if (! is_array($argument))
                    {
                        $argument = NULL;
                        $content  = "Invalid argument: expects JSON object.";
                        $error    = TRUE;
                    };
                };

                //call tool
                if (! $error)
                {
                    $tool    = $this->mcp_tool_list[$name] ?? [];
                    $reply   = $this->mcp_request(
                        $tool["server"] ?? NULL,
                        fn($client) => $client->tools_call(
                            $tool["call"] ?? $name,
                            $argument,
                            ["mirror" => $tool["header"] ?? [],
                             "limit"  => $parts["response"] ?? NULL]),
                        $client);
                    $error   = ($reply === FALSE) || (bool)($reply["isError"] ?? FALSE);
                    $content = ($reply === FALSE) ? ($client?->error ?? "Server unavailable.") :
                               mcp_client::to_content($reply, $accept);

                    //text exceeds limit
                    if (strlen(is_array($content) ? implode(array_column($content, "text")) : $content) > CMS_HTTP_LIMIT)
                    {
                        $error   = TRUE;
                        $content = "Response exceeds " . CMS_HTTP_LIMIT . " bytes.";
                    };

                    //task completed
                    if (! $error && ($name === "task_completed"))
                    {
                        $this->task_summary = is_scalar($argument["summary"] ?? NULL) ? (string)$argument["summary"] : "";
                        $this->task_compact = $argument["compact"] ?? [];
                    };

                    //attach content block to next message
                    if (! $error && ($name === "inspect_data"))
                    {
                        $type  = array_column($this->inspect_type, "type");
                        $entry = array_column($this->inspect_type, NULL, "type")[$argument["block"]["type"]] ?? NULL;

                        //block type unsupported
                        if (! $entry)
                        {
                            $error   = TRUE;
                            $content = "Block type `" . $argument["block"]["type"] . "` not supported: " .
                                       "expects `" . implode("`, `", $type) . "`.";
                        }

                        //block address missing
                        elseif (
                                 nstre($entry["address"] ?? "")
                                 &&
                                 ! (is_string($address = array_get_path($argument["block"], $entry["address"])) && nstre($address))
                               )
                        {
                            $error   = TRUE;
                            $content = "Block `" . $entry["type"] . "` malformed: " .
                                       "expects " . ($entry["description"] ?? "") . ".";
                        }

                        //attach block
                        else
                        {
                            //set template defaults
                            foreach ($entry["default"] ?? [] AS $_path => $_value)
                                if (array_get_path($argument["block"], $_path) === NULL)
                                    array_set_path($argument["block"], $_path, $_value);

                            array_push($attach,
                                ["type" => "text", "text"  => "Attachments of `$name` ($id):"],
                                ["type" => "raw",  "block" => $argument["block"]]);
                        };
                    };

                    //file attached to reply
                    if (! $error && ($name === "attach_file"))
                    {
                        foreach ((array)($reply["content"] ?? []) AS $part)
                        {
                            //link to existing file of conversation
                            if (
                                 (($part["type"] ?? "") === "resource_link")
                                 &&
                                 (($file = $this->attachment_file($part["uri"] ?? "")) !== FALSE)
                                 &&
                                 is_file($this->attachment_path($file))
                               )
                                $this->reply_file[$file] = $this->attachment_info($file, $part["name"] ?? $file);
                        };
                    };
                };

                //repeated call
                $batch[$hash] = ($batch[$hash] ?? 0) + 1;
                $count        = ($this->call_count[$hash] ?? 0) + $batch[$hash];
                if ($count >= CMS_AGENT_REPEAT_LIMIT)
                {
                    $note = "\n\n(**Note:** this call was made $count times " .
                            "with identical arguments in this conversation.)";

                    if (is_array($content)) $content[] = ["type" => "text", "text" => $note];
                    else                    $content  .= $note;
                };
            }

            //error
            else
            {
                $content = $this->mcp_local->error ?? "Internal error.";
            };

            //shape content parts
            if (is_array($content))
            {
                //attach binary parts
                if (isset($parts["attach"]))
                {
                    $_attach = array_filter($content, fn($part) => $part["type"] === "binary");
                    if ($_attach) array_push($attach, ["type" => "text", "text" => "Attachments of `$name` ($id):"], ...$_attach);
                    $content = implode("\n", array_map(fn($part) => ($part["type"] === "text") ? $part["text"] :
                               ltrim($part["uri"] . " (" . $part["mime"] . ") attached to the next message"), $content));
                }

                //shape part blocks
                else
                {
                    $content = $this->shape_part($content);
                };
            };

            $block[] = $this->replace_placeholder(
                $result["block"],
                ["id"      => $id,
                 "name"    => $name,
                 "content" => $content,
                 "error"   => $error ? TRUE : NULL]);
            $list[] = ["id" => $id, "error" => $error] + ($interrupted ? ["interrupted" => TRUE] : []);
        };

        if (blank($block)) return FALSE;

        //store results
        if (! $this->mcp_result($block, $list)) return FALSE;

        //store attachments
        if ($attach)
        {
            $message = $this->replace_placeholder($parts["attach"], ["content" => $this->shape_part($attach)]);
            if (! $this->message_add($message, "result", ["from" => "tool"])) return FALSE;
        };

        //record completed task
        if (isset($this->task_summary)) $this->evaluate_task();

        return TRUE;
    }

//--------------------------------------------------------------------------------------------------

    private function mcp_server_init()
    {
        //load registry once
        if (($this->mcp_registry === NULL) && cms_load("mcp_registry"))
            $this->mcp_registry = new mcp_registry(
                ["timeout_total" => $this->request_timeout,
                 "timeout_chunk" => $this->request_timeout]);

        //accessible servers
        $this->mcp_client = $this->mcp_registry?->list($this->user) ?? [];

        //pwnc executes mcp
        if (! isset($this->option["server"])) return;

        //provider executes mcp
        $list = [$this->option]; //local mcp server
        foreach ($this->mcp_client AS $id => $client)
            $list[] = ["mcp_name"  => $id,
                       "mcp_url"   => $client->url,
                       "mcp_token" => $client->token] + $this->option;

        $server = $this->template["server"];
        $this->option["server"] = $this->tool_list = $this->mcp_masked = [];

        foreach ($list AS $value)
        {
            $this->option["server"][] = $this->replace_placeholder($server["entry"],   $value);
            $this->tool_list[]        = $this->replace_placeholder($server["toolset"], $value);

            //server list masking tokens
            if (nstre($value["mcp_token"] ?? "")) $value["mcp_token"] = CMS_AGENT_OMITTED_TEXT;
            $this->mcp_masked[] = $this->replace_placeholder($server["entry"], $value);
        };
    }

//--------------------------------------------------------------------------------------------------

    private function mcp_request($id,
                                 $callback,
                                 &$client = NULL)
    {
        $local  = $id === NULL;
        $client = $local ? $this->mcp_local : ($this->mcp_client[$id] ?? NULL);
        if ($client === NULL) return FALSE;

        $result = $callback($client);

        //renewed token once
        if (

        //failed external request
             ($result === FALSE) && ! $local
             &&

        //unauthorized
             in_array((int)($client->header["#status"] ?? 0), [401, 403], TRUE)
             &&

        //reauthorized
             (($token = $this->mcp_registry->token($id, $client->header)) !== FALSE)
             &&

        //new token
             ($token !== $client->token)
           )

        //reexecute
        {
            $client = $this->mcp_client[$id] = $this->mcp_registry->client($id, $token);
            $result = $callback($client);
        };

        return $result;
    }

//--------------------------------------------------------------------------------------------------

    private function mcp_result($block,
                                $list)
    {
        foreach ($this->mcp_result_entry($block, $list) AS [$data, $type, $option])
            if (! $this->message_add($data, $type, $option)) return FALSE;

        return TRUE;
    }

//--------------------------------------------------------------------------------------------------

    private function mcp_result_entry($block,
                                      $list)
    {
        $result = $this->template["result"];

        //grouped
        if (isset($result["message"]))
            return [[$this->replace_placeholder($result["message"], ["block" => $block]),
                     "result", ["from" => "tool", "tools" => $list]]];

        //ungrouped
        return array_map(fn($value, $entry) => [$value, "result", ["from" => "tool", "tools" => [$entry]]],
                         $block, $list);
    }

//--------------------------------------------------------------------------------------------------

    private function mcp_abort($killed = TRUE)
    {
        if (! $this->call_open) return TRUE; //no unanswered tool call

        //error result per unanswered call
        $block = [];
        $list  = [];
        foreach ($this->call_open AS $id => $name)
        {
            $block[] = $this->replace_placeholder(
                $this->template["result"]["block"],
                ["id"      => $id,
                 "name"    => $name,
                 "content" => $killed ? "Tool execution aborted: outcome unknown." :
                                        "Tool call not executed: output limit reached.",
                 "error"   => TRUE]);
            $list[] = ["id" => $id, "error" => TRUE] + ($killed ? ["aborted" => TRUE] : []);
        };

        //store results
        return $this->mcp_result($block, $list);
    }

//--------------------------------------------------------------------------------------------------

    private function mcp_generate($name,
                                  $content,
                                  $argument = [],
                                  $error    = FALSE)
    {
        $path = $this->template["call"];
        $id   = unique_id();
        if (blank($argument))                  $argument = (object)[];
        if ($path["argument_encode"] ?? FALSE) $argument = json_encode($argument, JSON_INVALID_UTF8_SUBSTITUTE);

        //generate synthetic tool call
        $entry = [];
        array_set_path($entry, $path["id"]       ?? "id",       $id);
        array_set_path($entry, $path["name"]     ?? "name",     $name);
        array_set_path($entry, $path["argument"] ?? "argument", $argument);
        if (nstre($path["type"] ?? "")) $entry["type"] = $path["type"];

        $reply   = $this->replace_placeholder($this->template["synthetic"], ["call"  => [$entry]]);
        $message = $this->replace_placeholder($this->template["assistant"], ["reply" =>  $reply]);
        $tools   = [["id" => $id, "name" => $name]];

        //generate synthetic tool result
        $result = $this->template["result"];
        $block  = $this->replace_placeholder(
            $result["block"],
            ["id"      => $id,
             "name"    => $name,
             "content" => $content,
             "error"   => $error ? TRUE : NULL]);

        //entries of call and result
        $list = [[$message, "message", ["from" => "user." . $this->user, "tools" => $tools]],
                 ...$this->mcp_result_entry([$block], [["id" => $id, "error" => $error, "synthetic" => TRUE]])];

        //read turn queue
        $turn = $this->queue->turn_get();
        if ($turn === FALSE) { $this->queue->close(); return FALSE; };

        //open turn if required
        $flag = is_array($turn) || $this->queue->turn_open(NULL);

        //queue entries
        $flag = $flag && $this->queue->entry_add($turn["callback"] ?? NULL, $list);

        //adopt entries of new turn
        if ($flag && ! is_array($turn)) $this->queue_adopt();
        $this->queue->close(); //close turn queue

        if (! $flag || ! $this->run_queue()) return FALSE;

        cms_daemon_run();
        return TRUE;
    }

//--------------------------------------------------------------------------------------------------
//   EVALUATION
//--------------------------------------------------------------------------------------------------

    private function evaluate_task()
    {
        if (! cms_load("agent_eval")) return;
        $eval = new agent_eval();

        //retrieve last task
        $task = $eval->get_task($this->user, $this->id);
        if ($task === FALSE) return; //lookup failed

        //read context file
        $hfile = fopen($this->context_path(), "rb");
        if ($hfile === FALSE) return; //no context file

        flock($hfile, LOCK_SH);

        //last evaluated entry
        $last = (int)($task["last"] ?? 0);

        //uncompleted or completed in current turn with no further pending completion
        $open = isset($task) && (($task["status"] !== "completed") || ($this->task_completed && ! isset($this->task_summary)));

        //continue or start task
        $_task = $open ?

        //continue
                 array_diff_key($task, ["time" => 0, "rating" => 0]) :

        //new task
                 ["agent"        => $this->user,
                  "context"      => $this->id,
                  "id"           => $last,
                  "status"       => "open",
                  "summary"      => "",
                  "fail"         => 0,
                  "request"      => 0,
                  "retry"        => 0,
                  "tool"         => 0,
                  "tool_fail"    => 0,
                  "duration"     => 0,
                  "token_input"  => 0,
                  "token_cache"  => 0,
                  "token_output" => 0];

        $_task["last"] = $last;

        if (isset($this->task_summary))
        {
            $_task["status"]  = "completed";
            $_task["summary"] = $this->task_summary;
        };

        $error_path = $this->template["value"]["error"] ?? "";
        $pattern    = $this->template["retry"] ?? "";

        $time    = NULL;  //time of request
        $retry   = FALSE; //error allows retry
        $request = FALSE; //request since stop

        //start after last processed entry
        fseek($hfile, $last);

        //read entries
        while (($entry = fgets($hfile)) !== FALSE)
        {
            //parse entry
            $json = json_decode($entry, TRUE);
            if (! is_array($json)) break; //corrupted

            //set last processed entry
            $_task["last"] = ftell($hfile);

            //entry time
            $_time = (int)($json["time"] ?? 0);

            //accumulate token usage
            foreach (["input", "cache", "output"] AS $key)
                $_task["token_$key"] += (int)($json["usage"][$key] ?? 0);

            //process by type
            switch ($json["type"] ?? "")
            {
            case "request":

                $_task["request"]++;           //count request
                if ($retry) $_task["retry"]++; //count retry
                $retry   = FALSE;
                $request = TRUE;
                $time    = $_time;
                break;

            case "response":

                //accumulate response time
                if (isset($time)) $_task["duration"] += max(0, $_time - $time);
                $time = NULL;

                //retrieve error text
                $data  = $json["data"] ?? NULL;
                $error = is_array($data) ? array_get_path($data, $error_path) : NULL;

                //check if error allows retry
                $retry = is_scalar($error) && nstre($error) &&              //error
                         nstre($pattern) && preg_match($pattern, $error) && //retryable
                         ($this->context_overflow($data) === FALSE);        //not overflow
                break;

            case "message":
            case "result":

                //count tool calls and fails
                foreach ((array)($json["tools"] ?? []) AS $tool)
                {
                    if (! isset($tool["error"]))       continue; //not executed yet
                    if ($tool["interrupted"] ?? FALSE) continue; //user interruption
                    if ($tool["aborted"] ?? FALSE)     continue; //process killed
                    if ($tool["synthetic"] ?? FALSE)   continue; //artificial tool call

                    $_task["tool"]++;
                    if ($tool["error"]) $_task["tool_fail"]++;
                };
                break;

            case "stop":

                //retrieve stop reason
                $reason = $json["data"]["reason"] ?? "";
                if ($reason === "Process was killed.") break; //not agent responsibility

                $retry = FALSE; //reset

                //error before request
                $_request = $request;
                $request  = FALSE;
                if (! $_request && ($json["data"]["error"] ?? FALSE)) break; //not agent responsibility

                //classify stop reason
                $interrupted = $reason === "Run interrupted.";
                $failed      = ! $interrupted &&                          //not user interruption
                               (($json["data"]["error"] ?? FALSE) ||      //error
                                ($reason === "Request limit exceeded.")); //except exceedance

                //count fails
                $_task["fail"] += $failed;

                //set status by stop reason
                if ($_task["status"] !== "completed")
                    $_task["status"] = $interrupted ? "interrupted" : ($failed ? "failed" : "open");
            };
        };

        fclose($hfile);

        if (($_task["last"] === $last) && //no new entries
            ! isset($this->task_summary)) //no completion call
            return;

        //origin of new task
        if (! $open)
        {
            $_task["origin"] = match (TRUE)
            {
                $this->owner === CMS_TRIGGER_USER    => "trigger",
                isset($this->option_raw["callback"]) => "call",
                $this->owner === $this->user         => "self",
                permission_is_agent($this->owner)    => "call",
                default                              => "chat"
            };
        };

        //store task and clear summary
        if ($eval->set_task($_task)) $this->task_summary = NULL;
    }

//--------------------------------------------------------------------------------------------------
//   TEMPLATE
//--------------------------------------------------------------------------------------------------

    private static function template_placeholder_extract($node)
    {
        $list = [];
        $node = (array)$node;

        array_walk_recursive($node, function($leaf) use (&$list)
        {
            if (is_string($leaf) && preg_match_all("/%([^%]+)%/", $leaf, $match))
                array_push($list, ...$match[1]);
        });

        return $list;
    }

//--------------------------------------------------------------------------------------------------

    static function template_option_extract($node,
                                            $capability = [])
    {
        //system placeholders
        $system = ["api_key", "authorization", "endpoint", "message", "model", "server", "system", "tool"];

        //remove unsupported or disabled capabilities
        foreach ($capability AS $value) unset($node["request"]["[$value]"]);

        //extract placeholders
        $list = [];
        foreach (["header", "request", "url"] AS $value)
        {
            foreach (self::template_placeholder_extract($node[$value] ?? []) AS $_value)
            {
                if (in_array($_value, $system, TRUE)) continue; //skip system placeholder
                $default       = $node["default"][$_value] ?? NULL;
                $list[$_value] = is_scalar($default) ? $default : NULL;
            };
        };

        //system settings
        $list += self::template_option_system($node);

        ksort($list, SORT_NATURAL);
        return $list;
    }

//--------------------------------------------------------------------------------------------------

    private static function template_option_system($node)
    {
        $list = ["mcp_url"     => CMS_MODULES_URL . "mcp.php",                                  //mcp server url
                 "mcp_name"    => CMS_DOMAIN,                                                   //mcp server name
                 "limit"       => $node["default"]["limit"]       ?? CMS_AGENT_REQUEST_LIMIT,   //requests per run
                 "timeout"     => $node["default"]["timeout"]     ?? CMS_AGENT_REQUEST_TIMEOUT, //request timeout
                 "retry_delay" => $node["default"]["retry_delay"] ?? CMS_AGENT_RETRY_DELAY];    //seconds between retries
        if (isset($node["server"])) $list["internal"] = NULL;                                   //internal tool execution
        return $list;
    }

//--------------------------------------------------------------------------------------------------

    private static function template_option_combine($data,
                                                    $node,
                                                    $option = NULL)
    {
        //named fields
        $array = [];
        if (nstre($data["endpoint"] ?? ""))
            $array["endpoint"] = $data["endpoint"];

        if (nstre($data["model"] ?? ""))
            $array["model"] = $data["model"];

        if (nstre($data["api_key"] ?? ""))
        {
            $array["api_key"]       = $data["api_key"];
            $array["authorization"] = "Bearer " . $data["api_key"];
        };

        return (array)$option +
               $array +
               agent_option_parse($data["option"] ?? "") +
               (array)($node["default"] ?? []);
    }

//--------------------------------------------------------------------------------------------------

    static function template_capability_extract($node)
    {
        $list = [];
        foreach ($node["request"] ?? [] AS $key => $value)
        {
            //skip required field
            if (! is_string($key) || ($key[0] !== "[") || ($key[-1] !== "]")) continue;

            //skip system placeholder
            if (array_intersect(self::template_placeholder_extract($value), ["server", "system"])) continue;

            //add capability
            $list[] = substr($key, 1, -1);
        };

        //add binary type and field capability
        $list = array_unique([...$list, ...self::template_binary_extract($node),
                              ...array_keys($node["capability"]["field"] ?? [])]);

        sort($list, SORT_NATURAL);
        return $list;
    }

//--------------------------------------------------------------------------------------------------

    private static function template_binary_extract($node)
    {
        return [...array_column(array_column($node["result"]["part"]["binary"] ?? [], "block"), "type"),
                ...array_column($node["result"]["part"]["inspect"] ?? [], "type")];
    }

//--------------------------------------------------------------------------------------------------

    private static function template_tool_extract($node)
    {
        $list = [];
        foreach ($node["request"] ?? [] AS $key => $value)
        {
            //skip required field
            if (! is_string($key) || ($key[0] !== "[") || ($key[-1] !== "]")) continue;

            //add tool capability
            if (in_array("tool", self::template_placeholder_extract($value), TRUE))
                $list[] = substr($key, 1, -1);
        };

        return $list;
    }

//--------------------------------------------------------------------------------------------------
//   CAPABILITY
//--------------------------------------------------------------------------------------------------

    static function capability_update($data,
                                      $prev,
                                      $enabled,
                                      $node = NULL)
    {
        //reset
        unset($data["capability_unsupported"], $data["capability_disabled"]);

        //load provider template
        $node ??= agent_template_read($data["api"] ?? "");
        if ($node === NULL) return $data;

        //check for configuration change
        $flag = (bool)array_filter(["api", "endpoint", "model"],
                                   fn($key) => ($data[$key] ?? "") !== ($prev[$key] ?? ""));

        //retrieve unsupported capabilities
        $unsupported  = $flag ? [] : split_ws($prev["capability_unsupported"] ?? "");
        $_unsupported = $unsupported;
        $capability   = $node["capability"] ?? NULL;

        if (is_array($capability) && cms_load("http"))
        {
            //retrieve model description
            $option = self::template_option_combine($data, $node);
            $reply  = http_request(
                self::replace_placeholder($capability["url"] ?? "", $option),
                ["header" => self::replace_placeholder($capability["header"] ?? [], $option)]);

            //supported capabilities
            $json      = ($reply === FALSE) ? NULL : json_decode($reply, TRUE);
            $list      = array_map(fn($path) => (array)array_get_path($json, $path), (array)($capability["list"] ?? ""));
            $supported = in_array([], $list, TRUE) ? [] : array_merge(...$list); //incomplete answer

            if ($supported)
            {
                $_unsupported = [];
                foreach ($capability["field"] ?? [] AS $key => $value)
                {
                    if (! in_array($value, $supported, TRUE)) $_unsupported[] = $key;
                };
            };
        };

        //keep disabled capabilities unless configuration changed
        $disabled = $flag ? [] : array_diff(
            self::template_capability_extract($node), $enabled, $unsupported, $_unsupported);

        //set updated capabilities
        if ($_unsupported) $data["capability_unsupported"] = implode("\n", $_unsupported);
        if ($disabled)     $data["capability_disabled"]    = implode("\n", $disabled);

        return $data;
    }

//--------------------------------------------------------------------------------------------------
//   INFO
//--------------------------------------------------------------------------------------------------

    static function info_append($text,
                                $info = "")
    {
        return (stre($info) && (strpos((string)$text, CMS_AGENT_INFO_SEPARATOR) === FALSE)) ?
               $text : $text . CMS_AGENT_INFO_SEPARATOR . $info;
    }

//--------------------------------------------------------------------------------------------------

    static function info_extract($message)
    {
        return (($pos = strrpos($message, CMS_AGENT_INFO_SEPARATOR)) === FALSE) ? [$message] :
               [substr($message, 0, $pos), substr($message, $pos + strlen(CMS_AGENT_INFO_SEPARATOR))];
    }

//--------------------------------------------------------------------------------------------------

    static function info_stripchar($text,
                                   $replacement = "")
    {
        return str_replace(CMS_AGENT_INFO_SEPARATOR, $replacement, (string)$text);
    }

//--------------------------------------------------------------------------------------------------
//   HELPER
//--------------------------------------------------------------------------------------------------

    private function daemon_key()
    {
        return $this->owner . "." . $this->user . "." . $this->id;
    }

//--------------------------------------------------------------------------------------------------

    private static function hash($value,
                                 $prefix = "")
    {
        return hash("xxh3", $prefix . json_encode($value, JSON_INVALID_UTF8_SUBSTITUTE));
    }

//--------------------------------------------------------------------------------------------------

    private static function replace_placeholder($array,
                                                $replacement)
    {
        if (! is_array($array))
        {
            if (! is_string($array)) return $array;

            //full replacement
            if (preg_match("/^%([^%]+)%$/", $array, $match))
                return $replacement[$match[1]] ?? NULL;

            //partial replacement
            return preg_replace_callback(
                "/%([^%]+)%/",
                fn($match) => (string)($replacement[$match[1]] ?? ""),
                $array);
        };

        $result  = [];
        $is_list = array_is_list($array);

        foreach ($array AS $key => $value)
        {
            $value    = self::replace_placeholder($value, $replacement);
            $optional = is_string($key) && ($key[0] === "[") && ($key[-1] === "]");

            //omit optional field on blank value
            if (($optional || $is_list) && blank($value)) continue;

            //remove brackets
            if ($optional) $key = substr($key, 1, -1);

            $result[$key] = $value;
        };

        return $result;
    }

//--------------------------------------------------------------------------------------------------

    static function generate_id()
    {
        return date("Y-m-d_H-i-s") . "_" . unique_id();
    }
};