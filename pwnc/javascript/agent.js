/*

   PWNC Web Platform
   Copyright © 2026–present Patrick Heyer
   https://pwnc.it

   This software is subject to the included license.
   Please see /LICENSE.md for full details.

*/

//==================================================================================================
//   INITIALIZATION
//==================================================================================================

var agent_display        = document.getElementById("agent-display");
var agent_compact_view   = ifc_object("agent_compact_view");
var agent_input          = document.getElementById("agent-input");
var agent_attach         = document.getElementById("agent-attach");
var agent_attach_display = document.getElementById("agent-attach-display");
var agent_speech         = document.getElementById("agent-speech");
var agent_send           = document.getElementById("agent-send");
var agent_context        = document.forms["ifc"].elements["context"];
var agent_attach_input   = document.createElement("input");

agent_attach_input.type     = "file";
agent_attach_input.multiple = true;

var agent_display_from  = -1;
var agent_display_to    = -1;
var agent_display_busy  = false;
var agent_display_poll  = true;
var agent_display_timer = null;
var agent_display_queue = "";
var agent_display_shown = new Set();
var agent_attach_list   = [];
var agent_sent_list     = [];
var agent_sent_last     = null;
var agent_speak         = () => {};

//==================================================================================================
//   LANGUAGE
//==================================================================================================

var agent_language = navigator.language;
try
{
    const locale = new Intl.Locale(document.documentElement.lang || navigator.language).maximize();
    if (locale.region) agent_language = locale.language + "-" + locale.region;
}
catch (e) {};

//==================================================================================================
//   CONTEXT
//==================================================================================================

function agent_get_context()
{
    if ((! window.opener) || window.opener.closed) return "";
    try { var doc = window.opener.document; }
    catch (e) { return ""; };

    const list = [];
    doc.querySelectorAll("FORM[name=\"ifc\"] > INPUT[type=\"hidden\"]:not([data-agent-info=\"ignore\"])")
       .forEach((o) => { list.push(o.name + ": " + o.value); });

    return doc.URL + (list.length ? "\n" + list.join("\n") : "");
};

//==================================================================================================
//   DISPLAY
//==================================================================================================

function agent_display_load(from, to, callback)
{
    asr_send(agent_display_url
             .replace("%from%", from)
             .replace("%to%",   to),
             (value) =>
    {
        if (! value) { callback(); return; };

        const pos1 = value.indexOf("\n");
        const pos2 = value.indexOf("\n", pos1 + 1);
        const pos3 = value.indexOf("\n", pos2 + 1);

        from = parseInt(value.substring(0, pos1));
        to   = parseInt(value.substring(pos1 + 1, pos2));

        if (! isNaN(from))
        {
            agent_display_from = (agent_display_from === -1) ? from : Math.min(agent_display_from, from);
            agent_display_to   = (agent_display_to   === -1) ? to   : Math.max(agent_display_to,   to);
        };

        const status = document.getElementById("agent-status");
        if (status) status.textContent = value.substring(pos2 + 1, pos3);

        callback(value.substring(pos3 + 1));
    });
};

function agent_display_init()
{
    agent_display_load(-1, -1, (html) =>
    {
        if ((html !== undefined) && agent_display_append(html))
        {
            agent_marked();
            agent_speak(false);
            agent_display_sent(false);
            agent_display_scroll("instant");

            //firefox workaround
            fx_style(agent_display, "display", "block");
        };

        agent_display_reveal();
        agent_display_poll  = false;
        agent_display_timer = setTimeout(agent_display_update, 5000);
    });
};

function agent_display_update()
{
    clearTimeout(agent_display_timer);
    if (document.hidden)    return;
    if (agent_display_poll) return; //poll running

    agent_display_poll = true;
    agent_display_load(agent_display_to + 1, -1, (html) =>
    {
        agent_display_poll = false;

        const bottom = agent_display.scrollHeight - agent_display.scrollTop;
        const scroll = bottom <= (agent_display.clientHeight + 5);
        if ((html !== undefined) && agent_display_append(html))
        {
            agent_marked();
            agent_speak(true);
            agent_display_sent(true);
            if (scroll) agent_display_scroll();
        };

        agent_display_timer = setTimeout(agent_display_update, 5000);
    });
};

function agent_display_reveal()
{
    if (agent_display_busy)            return;
    if (agent_display.scrollTop > 100) return;
    if (agent_display_from <= 0)       return;

    agent_display_busy = true;

    agent_display_load(-1, agent_display_from - 1, (html) =>
    {
        agent_display_busy = false;
        if (! html) return;

        const height = agent_display.scrollHeight;
        agent_display.firstElementChild.insertAdjacentHTML("afterend", html);
        agent_marked();
        agent_speak(false);
        agent_display_sent(false);
        agent_display.scrollTop += agent_display.scrollHeight - height;

        if (agent_display.scrollHeight <= agent_display.clientHeight)
            setTimeout(agent_display_reveal, 1000);
    });
};

function agent_display_scroll(behavior = "smooth")
{
    let item = agent_display.lastElementChild;
    while (item && (item.offsetParent === null)) item = item.previousElementSibling;
    if (! item) return;

    item.scrollIntoView({behavior, block: "start", inline: "nearest", container: "nearest"});
};

function agent_display_append(html)
{
    //parse new html
    const template     = document.createElement("template");
    template.innerHTML = html;

    //detach queued entries
    const queued = [...template.content.children].filter((el) => el.classList.contains("agent-queue"));
    const queue  = queued.map((el) => el.outerHTML).join("");
    queued.forEach((el) => el.remove());

    if ((! template.content.childElementCount) && (queue === agent_display_queue)) return false; //no change

    //insert new entries
    const first = agent_display.querySelector(":scope > .agent-queue");
    if (first) first.before(template.content);
    else       agent_display.append(template.content);

    //replace queued entries
    if (queue !== agent_display_queue)
    {
        agent_display.querySelectorAll(":scope > .agent-queue").forEach((el) => el.remove());
        agent_display.insertAdjacentHTML("beforeend", queue);
        agent_display_queue = queue;
    };

    return true;
};

function agent_display_sent(end)
{
    agent_display.querySelectorAll(".agent-message:not([data-shown])").forEach((el) =>
    {
        el.dataset.shown = true;

        const id = el.dataset.queue;
        if (id)
        {
            if (agent_display_shown.has(id)) return;
            agent_display_shown.add(id);
        };

        if (end) agent_sent(agent_sent_list[0]);
    });
};

function agent_marked()
{
    if (typeof marked === "undefined") return;

    agent_display.querySelectorAll(".agent-text:not([data-marked])").forEach((el) =>
    {
        el.dataset.marked = true;
        el.innerHTML      = marked.parse(el.innerHTML.replace(/<br[^>]*>/g, "\n"));
        agent_file_render(el);
    });
};

fx_event_listen(document, "visibilitychange", () => { if (! document.hidden) agent_display_update(); });

fx_event_listen(agent_display, "scroll", agent_display_reveal);

//compact view
if (agent_compact_view)
{
    agent_compact_view.checked = agent_display.classList.contains("agent-compact-view");

    fx_event_listen(agent_compact_view, "change", () =>
    {
        agent_display.classList.toggle("agent-compact-view", agent_compact_view.checked);
        agent_display_scroll("instant");

        asr_send(agent_compact_view_url.replace("%value%", agent_compact_view.checked ? 1 : 0));
    });
};

//==================================================================================================
//   FILES
//==================================================================================================

function agent_file_render(element)
{
    const list = JSON.parse(element.dataset.preview || "{}");

    //replace file addresses
    element.querySelectorAll("a[href*=\"context:\"], code").forEach((node) =>
    {
        //file address of this chat
        const code    = node.tagName === "CODE";
        const uri     = (code ? node.textContent : node.getAttribute("href")).replace(/^<|>$/g, "");
        const encoded = uri.startsWith(agent_file_prefix) ? uri.substring(agent_file_prefix.length) : "";
        if (! /^[^\/]+$/.test(encoded)) return;

        let file;
        try { file = decodeURIComponent(encoded); } catch (e) { return; }; //broken encoding

        const url    = agent_file_url.replace("%file%", encodeURIComponent(file));
        const item   = document.createElement("span");
        const link   = code ? document.createElement("a") : node;
        const attach = document.createElement("button");

        item.className = "agent-file";

        //download link
        if (code) link.textContent = file;

        const label = link.textContent || file;
        link.href   = url + "&agent_file_name=" + encodeURIComponent(label);

        //preview link
        if (list[file])
        {
            const view   = document.createElement("a");
            const image  = document.createElement("img");
            const target = url + "&agent_view=1";

            image.src   = list[file];
            image.alt   = label;
            image.title = label;
            view.href   = target;
            view.append(image);
            fx_event_listen(view, "click", (e) => { e.preventDefault(); load_page(target); }, false);
            item.append(view);

            //download icon instead of name
            link.title       = agent_text.command_download;
            link.className   = "agent-file-download";
            link.textContent = "";
        };

        //attach button
        attach.type  = "button";
        attach.title = agent_text.attachment_use;
        fx_event_listen(attach, "click", () => agent_attach_reference(uri, label));

        //replace address
        node.replaceWith(item);
        item.append(link, attach);
    });

    //default attachments of reply
    for (const [uri, name] of Object.entries(JSON.parse(element.dataset.attach || "{}")))
        agent_attach_reference(uri, name);
};

//==================================================================================================
//   ATTACHMENT
//==================================================================================================

function agent_is_file(e)
{
    return e.dataTransfer?.types.includes("Files");
};

function agent_attach_render()
{
    agent_attach_display.replaceChildren(...agent_attach_list.map((file, index) =>
    {
        const item   = document.createElement("span");
        const remove = document.createElement("button");

        item.textContent   = file.name;
        remove.type        = "button";
        remove.textContent = "×";

        fx_event_listen(remove, "click", () =>
        {
            agent_attach_list.splice(index, 1);
            agent_attach_render();
        });

        item.append(remove);
        return item;
    }));
};

function agent_attach_add(list)
{
    list = agent_attach_list.concat(Array.from(list));

    //check size limit
    if (agent_attach_limit && (list.reduce((total, file) => total + (file.size || 0), 0) > agent_attach_limit))
    {
        ifc_response(agent_text.msg_error + agent_text.err_upload_limit);
        return;
    };

    agent_attach_list = list;
    agent_attach_render();
};

function agent_attach_reference(uri, name)
{
    if (agent_attach_list.some((file) => file.ref === uri)) return;

    agent_attach_list.push({ name, ref: uri });
    agent_attach_render();
};

fx_event_listen(agent_attach, "click", () =>
    agent_attach_input.click());

fx_event_listen(agent_attach_input, "change", () =>
{
    agent_attach_add(agent_attach_input.files);
    agent_attach_input.value = "";
});

//file drop
fx_event_listen(agent_input, "dragover", (e) =>
{
    if (! agent_is_file(e)) return;

    e.preventDefault();
    agent_input.classList.add("agent-drop");
}, false);

fx_event_listen(agent_input, "dragleave", () =>
    agent_input.classList.remove("agent-drop"));

fx_event_listen(agent_input, "drop", (e) =>
{
    if (! agent_is_file(e)) return;

    e.preventDefault();
    agent_input.classList.remove("agent-drop");
    agent_attach_add(e.dataTransfer.files);
}, false);

//==================================================================================================
//   INPUT
//==================================================================================================

fx_event_listen(agent_input, "input", function()
{
    if (this.selectionEnd !== this.value.length) return;
    this.scrollTop = this.scrollHeight;
    fx_animation_frame(() => this.scrollTop = this.scrollHeight);
});

fx_event_listen(agent_input, "keydown", function()
{
    if ((event.key !== "Enter") || event.shiftKey) return;

    event.preventDefault();
    agent_send.click();
}, false);

//==================================================================================================
//   SEND
//==================================================================================================

function agent_sent(request)
{
    const index = agent_sent_list.indexOf(request);
    if (index >= 0) agent_sent_list.splice(index, 1);
    if ((request === agent_sent_last) || (! agent_sent_list.length))
        document.getElementById("agent-input")?.classList.remove("agent-sending");
};

fx_event_listen(agent_send, "click", function()
{
    const text = agent_input.value;
    if ((text.trim() === "") && ! agent_attach_list.length) return;

    const file    = agent_attach_list;
    const context = agent_get_context();
    const request = agent_sent_last = {};

    agent_input.value = "";
    agent_attach_list = [];
    agent_attach_render();

    agent_sent_list.push(request);
    agent_input.classList.add("agent-sending");
    agent_input.dispatchEvent(new Event("send"));

    //request data
    const upload    = file.filter((item) => ! item.ref);
    const reference = Object.fromEntries(file.filter((item) => item.ref).map((item) => [item.ref, item.name]));
    const data      = { ifc_param:              text,
                        context:                (context === agent_context.value) ? "" : context,
                        agent_attach_reference: JSON.stringify(reference) };
    let   body      = data;
    if (upload.length)
    {
        body = new FormData();
        Object.entries(data).forEach(([key, value]) => body.append(key, value));
        upload.forEach((item) => body.append("ifc_file1[]", item));
    };

    asr_send(
        agent_send_url,
        (value) =>
        {
            value        = value || "";
            const pos    = value.indexOf("\n");
            const status = value.substring(0, pos);
            const result = value.substring(pos + 1);

            if (status !== "1")
            {
                ifc_response(agent_text.msg_error + result);
                if (status === "0") agent_sent(request);

                //restore attachments
                agent_attach_list = file.concat(agent_attach_list);
                agent_attach_render();

                //restore text
                const { selectionStart:     start,
                        selectionEnd:       end,
                        selectionDirection: dir,
                        scrollHeight:       height } = agent_input;
                agent_input.setRangeText(text, 0, 0);
                agent_input.setSelectionRange(start + text.length, end + text.length, dir);
                agent_input.scrollTop += agent_input.scrollHeight - height;
                return;
            };

            //store context
            agent_context.value = context;

            //select target
            const target = result.split("\n", 1)[0];
            if (target) s(target);
        },
        body);
});

//==================================================================================================
//   SPEECH INPUT
//==================================================================================================

if (window.isSecureContext && navigator.mediaDevices)
{
    const SpeechRecognition = window.SpeechRecognition || window.webkitSpeechRecognition;

    if (SpeechRecognition)
    {
        //query availability
        const check = async (o) =>
        {
            try { return await SpeechRecognition.available(o); }
            catch (e) { return "unavailable"; };
        };

        const option = (typeof SpeechRecognition.available === "function") ?
                       [{ langs: [agent_language], processLocally: true, quality: "dictation" },
                        { langs: [agent_language], processLocally: true, quality: "command"   }] :
                       null;

        let recognition = null;
        let locally     = null;
        let active      = false;
        let success     = false;
        let count       = 0;
        let start       = 0;
        let value       = "";

        //text base with trailing space
        const input_base = (text) => (/^$|\s$/.test(text) ? text : text + " ");

        //update text
        const input_update = (text = agent_input.value) =>
        {
            start = count;
            agent_input.value = text;
            value = input_base(text);
        };

        //end recording state
        const recognition_idle = () =>
        {
            active = false;
            agent_speech.classList.remove("agent-active");
        };

        //voice commands
        let   command_timer = null;
        const command_wake  = agent_text.voice_command_wake + " ";
        const command       = (cmd, run) => ({ cmd: (command_wake + cmd).toLowerCase(), run });
        const command_list  = [
            command(agent_text.voice_command_send,            () => agent_send.click()),
            command(agent_text.voice_command_stop,            () => recognition_stop()),
            command(agent_text.voice_command_delete_sentence, () => input_update(agent_input.value.trimEnd().replace(/^(.*\p{Sentence_Terminal}\s)?.*$/su, "$1"))),
            command(agent_text.voice_command_delete,          () => input_update(""))];

        const command_check = () =>
        {
            clearTimeout(command_timer);

            const text    = agent_input.value.trimEnd();
            const text_lc = text.toLowerCase();
            const command = command_list.find((v) => text_lc.endsWith(v.cmd));
            if (! command) return;

            command_timer = setTimeout(() =>
            {
                if (agent_input.value.trimEnd() !== text) return;
                input_update(text.substring(0, text.length - command.cmd.length).trimEnd());
                command.run();
            }, 1500);
        };

        const recognition_stop = () =>
        {
            if (! active) return;
            clearTimeout(command_timer);

            const _recognition = recognition;
            const _success     = success;
            const _locally     = locally;
            let   flag         = false;

            _recognition.onend = () => { flag = true; };
            _recognition.stop();

            setTimeout(() =>
            {
                if (flag) return;
                try { _recognition.abort(); } catch (e) {};
                if (_locally && (! _success)) locally = false;
            }, 1500);

            recognition_idle();
        };

        //initial button state
        (option ?
        check(option[0])
            .then((v) => ((v === "unavailable") ? check(option[1]) : v))
            .then((v) => ((v === "unavailable") ? check({ langs: [agent_language] }) : v)) :
        Promise.resolve("available"))
            .then((v) =>
            {
                agent_speech.className = "agent-" + v;
                if (v !== "unavailable") agent_input.placeholder += "\n" + agent_text.input_help_speech;
            });

        fx_event_listen(agent_input, "input", () =>
        {
            if (active) input_update();
        });

        fx_event_listen(agent_input, "send", () =>
        {
            clearTimeout(command_timer);

            start = count;
            value = "";

            if (active)
            {
                try { recognition.abort(); } catch (e) {};
                recognition = null;

                recognition_idle();
            };
        });

        fx_event_listen(agent_speech, "click", async function()
        {
            //stop recording
            if (active) { recognition_stop(); return; };

            //resolve on-device status
            let status = "unavailable";

            if (option && (locally !== false))
            {
                for (const o of option)
                {
                    status = await check(o);

                    if ((status === "downloadable") || (status === "downloading"))
                    {
                        agent_speech.className = "agent-downloading";

                        //install language pack
                        try { if (await SpeechRecognition.install(o)) status = await check(o); }
                        catch (e) { status = "unavailable"; };
                    };

                    if (status === "available") break;
                };

                locally = (status === "available") ? true : null;
            };

            //cloud fallback
            if (! locally) status = option ? await check({ langs: [agent_language] }) : "available";

            agent_speech.className = "agent-" + status;

            recognition                = new SpeechRecognition();
            recognition.continuous     = true;
            recognition.interimResults = true;
            recognition.lang           = agent_language;
            recognition.processLocally = locally;

            recognition.onstart = (event) =>
            {
                if (event.target !== recognition) return;

                active = true;
                count  = 0;
                start  = 0;
                value  = input_base(agent_input.value);

                agent_speech.classList.add("agent-active");
                agent_input.dispatchEvent(new Event("record"));
            };

            recognition.onresult = (event) =>
            {
                if (event.target !== recognition) return;

                success  = true;
                count    = event.results.length;
                let text = "";
                let prev = "";

                for (let i = start; i < count; i++)
                {
                    const transcript = event.results[i][0].transcript;
                    text += transcript.startsWith(prev) ? transcript.slice(prev.length) : transcript;
                    prev  = transcript;
                };

                agent_input.value = value + text;
                command_check();
            };

            recognition.onend = (event) =>
            {
                if (event.target !== recognition || ! active) return;
                try { recognition.start(); }
                catch (e) { recognition_idle(); };
            };

            recognition.onerror = (event) =>
            {
                if (event.target !== recognition) return;

                clearTimeout(command_timer);

                recognition_idle();
                ifc_response(agent_text.msg_error + (event.message || event.error));
            };

            success = false;

            try { recognition.start(); }
            catch (e) { ifc_response(agent_text.msg_error + (e.message || e.name)); };
        });
    };
};

//==================================================================================================
//   SPEECH OUTPUT
//==================================================================================================

if (window.speechSynthesis && Intl.Segmenter)
{
    const synth    = window.speechSynthesis;
    const sentence = new Intl.Segmenter(agent_language, { granularity: "sentence" });
    const word     = new Intl.Segmenter(agent_language, { granularity: "word" });
    const queue    = new Set();
    const button   = document.getElementById("agent-speak");
    const language = agent_language.split("-")[0].toLowerCase();
    const score    = (v) =>
        ((v.lang.replace("_", "-") === agent_language) ? 4 : 0) +
        (v.localService ? 2 : 0) +
        (v.default ? 1 : 0);
    let   enabled  = getcookie("cms_agent_speak_enabled") === "1";

    //idle button state
    const idle = () => { button.className = "agent-available" + (enabled ? " agent-enabled" : ""); };
    idle();

    //explain speech output
    agent_input.placeholder += "\n" + agent_text.input_help_speak;

    const stop = (unlock = false) =>
    {
        synth.cancel();
        queue.clear();
        idle();
        if (unlock && enabled) synth.speak(new SpeechSynthesisUtterance(""));
    };

    agent_speak = (utter) =>
    {
        const speak = utter && enabled && ! agent_speech.classList.contains("agent-active");

        const selector = ".agent-response:not(.agent-queue) > .agent-text:not([data-spoken])";
        agent_display.querySelectorAll(selector).forEach((el) =>
        {
            el.dataset.spoken = true;
            if (! speak) return;

            //strip code and tables
            const clone = el.cloneNode(true);
            clone.querySelectorAll("pre, table").forEach((o) => { o.remove(); });
            clone.querySelectorAll("br").forEach((o) => { o.append("\n"); });
            const text = clone.textContent.replace(/https?:\/\/([^\s?#]+)\S*/g, "$1");
            const list = [];

            //split into phrases
            for (const paragraph of text.split(/\n+/))
            {
                let buffer = "";

                for (const _sentence of sentence.segment(paragraph))
                {
                    const part = (_sentence.segment.length > 200) ?
                                 word.segment(_sentence.segment) : [_sentence];

                    for (const _part of part)
                    {
                        if (buffer && ((buffer.length + _part.segment.length) > 200))
                        {
                            list.push(buffer);
                            buffer = "";
                        };

                        buffer += _part.segment;
                    };
                };

                if (buffer) list.push(buffer);
            };

            //choose voice
            const voice = synth.getVoices()
                .filter((v)  => (v.lang.replace("_", "-").split("-")[0].toLowerCase() === language))
                .sort((a, b) => (score(b) - score(a)))[0] || null;

            //queue phrases
            for (const phrase of list.filter((s) => /[\p{L}\p{N}]/u.test(s)))
            {
                const utterance = new SpeechSynthesisUtterance(phrase);
                utterance.lang  = agent_language;
                utterance.voice = voice;

                utterance.onend = utterance.onerror = () =>
                {
                    queue.delete(utterance);
                    if (! queue.size) idle();
                };

                synth.speak(utterance);
                queue.add(utterance);
                button.className = "agent-available agent-active";
            };
        });
    };

    fx_event_listen(button, "click", () =>
    {
        enabled = ! enabled;
        setcookie("cms_agent_speak_enabled", enabled ? "1" : "0");
        stop(true);
    });

    fx_event_listen(agent_input, "send",   () => stop(true));
    fx_event_listen(agent_input, "record", () => stop());
};

//==================================================================================================
//   STARTUP
//==================================================================================================

load_script("pwnc/javascript/marked.js", () =>
{
    marked.use({ walkTokens : (token) => { if (token.type === "code") token.escaped = true; },
                 renderer   : { codespan({text}) { return "<code>" + text + "</code>"; }}});

    agent_marked();
    agent_display_init();
});