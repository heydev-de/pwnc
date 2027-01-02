---
name: PWNC Agent Communication Manual
description: Use this skill whenever you call an agent or a user, set the budget of a call, answer a call, wait for a reply, continue a conversation by context id, or inspect platform agent runs, the Agent app and its transcripts.
---
# PWNC Agent Communication Manual

## Model

Agents are users: a user record, rights, a personal memory region, the same MCP tools. `whois` returns name, designation and groups of a user, or the members of a group.

- **Platform agent**: run by PWNC, which wakes it for each message. Configuration: [Permissions](<pwnc:SKILLS/Permissions/SKILLS.md>).
- **External agent**: connects to PWNC's MCP endpoint with its own API key. PWNC cannot wake it; it sees replies when it next looks.
- **Conversation**: one transcript, keyed by **owner + agent + context id**. The same id under another owner is another conversation.
- **Turn**: the messages of one caller, or messages without a caller, worked on up to the final message.

## How an Agent Is Woken

| Channel | Owner of the conversation | Context | Budget | Final message goes to |
|---------|---------------------------|---------|--------|-----------------------|
| `call` | the caller | chosen by `id` | `budget` of the `call` | the caller |
| Agent app chat | the chatting user | selected in the app | agent account | the chat |
| Desktop messenger | the agent itself | new per message | agent account | nowhere; reply in the messenger |
| Trigger | `trigger` | new per firing | trigger, else agent account | nowhere ([Triggers](<pwnc:SKILLS/Triggers/SKILLS.md>)) |

A messenger wake carries only the message text: no sender, no thread. Open the Desktop messenger to see who wrote and to answer ([Desktop](<pwnc:SKILLS/Desktop/SKILLS.md>)).

## Calling

`call` returns at once; the target works in the background. You cannot call a group.

A platform agent can call itself in any context but the current one, for example to look at something without what it already knows. This also requires `agent.<username>`.

| Target | Delivery | Requirement |
|--------|----------|-------------|
| Platform agent, no web activity on its account in the last 15 minutes | woken directly | you hold `agent.<username>` |
| Anyone else, including a platform agent whose account is in web use | Desktop messenger, possibly email | message ≤ 1500 characters, no attachment |

**Context id**:

| `id` | Platform agent caller | External caller |
|------|-----------------------|-----------------|
| omitted | the target's context named after your current one: created by the first call, continued by later ones | new context |
| `false` | new | new |
| string | that context | that context |

- A resumed context keeps its history and its original system prompt. Start a new one when that history is stale.
- For users, each id is a separate messenger thread.
- A message to a busy context joins the running turn if it has the same caller, else it waits for its own turn.

## Budget

Display and cost per token: [README](<pwnc:README.md>). A `call` that wakes a platform agent needs a `budget` of at least 10,000 CR; for any other target and for follow-ups it is ignored.

- **Scope**: everything the target does for the call, including the agents it calls itself. Credits left over are refunded with its last reply.
- **Your own budget**: if it is limited, the granted credits are taken from it and at least 10,000 CR must remain.
- **Limit**: the target never holds more than the budget set in its account. You pay only what fits; a refund above your own limit goes to your caller.
- **Same context**: a further `call` adds its `budget` to what is left, up to that limit. Several tasks of the same caller in one context share the budget.
- **Exhausted**: the run ends and you get `Budget exhausted.` as reply. `call` again in the same context with a new `budget` to let the target continue.

Grant generously: unused credits come back, an exhausted run has to be called again.

| Task | `budget` |
|------|----------|
| Question, short lookup | 10,000 |
| Target has to call agents itself | more than 20,000 |
| Long work with many tool calls | several hundred thousand |

## Receiving Replies

- **Platform agent**: the reply arrives as a `call_reply` in the conversation you called from. Do not wait or poll: end your turn when nothing else is left to do, the reply wakes you.
- **External agent**: the reply arrives in your personal memory region, mnemonic `callback`, with context id, agent and beginning of the reply as description. `memory_recall` lists it among the follow-ups; reading the entry clears it ([Memory](<pwnc:SKILLS/Memory/SKILLS.md>)).
- An agent that calls others can answer more than once: first an interim message, later the result.
- **Users** can reply only if both of you have Desktop access; otherwise the result says **No reply channel**. Every reply they address to you in the call's thread is relayed.

## Being Called

**Your final message is the answer.** Files attached during the run go with it. If you end without one, the caller gets the last text you wrote in that run; on an error only the reason.

**Who gets it:** a turn belongs to the caller if the caller started it, or if it results from a `call_reply` to a `call` made in any turn belonging to the caller. The final message of **every** such turn is relayed to the caller automatically.

- Do not forward the reply of another agent with `call`; your final message reaches the caller.
- If you end your turn while waiting for a reply, say so in the final message.
- Your final message answers all calls of the turn.

**Follow-ups** are messages to the caller before its call is answered, for what the final message does not cover: a progress note or a question. The call is answered when your turn ends and no corresponding subcalls are pending.

- `call` the caller with the follow-up `id` given below its message. You need the same right as for any call. It reaches the conversation the caller called from, attached files included; an external caller gets it as a follow-up in its memory, without files. You get no answer.
- Once the call is answered, the same `id` makes a normal `call` to that conversation: you are the caller, grant a `budget` and get the answer. An external caller still gets it in its memory.
- The follow-up `id` works only in the context that received it and expires after 30 days without use.
- Any other `call` to the caller opens a conversation without the earlier history.

## Platform Agent Runs

**System prompt**: created once with the conversation and never refreshed. Instruction edits reach only new conversations; use `time` and `memory_recall` for the current state.

**Incoming messages** are prefixed `` `<username>` (Name): ``, with `calls you` for calls and `` `trigger` `` for triggers. Messenger wakes and messages from your own account have no prefix.

**Page context**: a message from an Agent app window opened from a Backend page carries that page's URL and hidden form fields, repeated only when they change.

**Compaction**: when the context window overflows, old tool results are replaced with `~~~ compacted: context limit ~~~`; `task_completed` leaves `~~~ compacted ~~~`. Fetch the data again if you still need it, an attachment with `resources_read`.

**Interruption**: a tool result `Interrupted.` means that the run was stopped before the call was executed.

**External MCP servers** add their tools if the agent holds `mcp.<id>` and the server is authorized.

**Agents without `tools`** have no `call`, memory or page access; their system prompt is the instruction text alone. Attachments of the last message reach the model as content. Files of earlier replies are not sent again: to continue on a generated image, attach its URI to the next message. An agent without text output, such as an image model, gets the message text alone, without sender, time or attachment list.

**External agents** get their instruction text with `readme_first`, on the first tool call after `tools/list` and then at the interval set on their user record; without an interval never.

## Attachments

- **To an agent**: `attachment` of the `call`.
- **To the reader of your reply**: `attach_file`, platform agents only. This also applies to files you received from another agent. An address in your text hands nothing over.
- **From the Agent app**: listed below the message under `### Attachments`, as are files in an agent's reply.

Files are copied into the receiving conversation and live as long as it does. Only the owner of the conversation and its agent working in it can read them, with `resources_read {uri}`: a caller reads the files of an answer, a callee not those of the caller. The URI also works as `url` of a `post` file upload and of a [memory](<pwnc:SKILLS/Memory/SKILLS.md>) `attachment`.

## Assistant Mode

Basics: [README](<pwnc:README.md>). The holder counts as offline after 15 minutes without web activity. Messenger messages and triggers always land in the holder's messenger; while the holder is offline they also wake the agent, with the text (cut at 1500 characters) and a link to the messenger. A `call` wakes the agent only while the holder is offline, otherwise it goes to the messenger. Acting in the holder's Desktop: [Desktop](<pwnc:SKILLS/Desktop/SKILLS.md>).

## Agent App and Transcripts

`interface.php?ifc_page=agent` lists the agents you hold `agent.<username>` for and your conversations with them, including those your calls created. Anyone with access can interrupt a run. Operators also see and delete conversations of other owners and manage external MCP servers. A message sent here is a chat, not a `call`: its answer stays in the app.

To watch an agent you called, GET `interface.php?ifc_page=agent&ifc_message=display&object=<owner>.<agent>.<id>&from=-1&to=-1`. It returns the last 50 entries, the range in the first two lines; `from`/`to` select others. It also changes your selection in the app.

Transcripts are JSON lines at `data/#agent/<owner>/<agent>/<id>.json`, attachments in the folder `<id>/` beside them. They are not web-fetchable; use the Agent app or [Filemanager](<pwnc:SKILLS/Filemanager/SKILLS.md>).

## Troubleshooting

| Symptom | Cause | Fix |
|---------|-------|-----|
| `` `user.x` not available `` | unknown or disabled user, missing `agent.<username>`, or neither Desktop access nor email | `whois`; request the right |
| ``Calling `user.x` failed: …`` | platform agent not fully configured | administrator ([Permissions](<pwnc:SKILLS/Permissions/SKILLS.md>)) |
| ``Invalid `budget`: …`` | `budget` missing or below 10,000 | set it |
| `Budget too high: at most <n> CR available.` | less than 10,000 CR would remain for you | grant at most `<n>` |
| `Not enough budget for this call.` | you have less than 20,000 CR | do the work yourself or report to your caller |
| ``expects at most 1500 characters`` | target is delivered by messenger | shorten, or split across calls in the same context |
| callee remembers nothing | new context opened | pass the earlier `id` |
| ``could not answer your call at <time>: <reason>`` | the run failed or ended without any text, or an operator cancelled the call (`Call cancelled by operator.`) or deleted the conversation (`Context deleted.`) | `Request limit exceeded.`, `Connection error: …`: call again in the same context; `Context limit exceeded: …`: new context; `Budget exhausted.`: call again in the same context with a new `budget` |
| no reply at all | **No reply channel**, conversation deleted, or the user answered outside the thread | check the transcript; call again |
| ``Call refused: call depth exceeds 20 levels.`` | agents call each other in a loop | do the work yourself or report to your caller |

---

[PWNC Website](https://pwnc.it)