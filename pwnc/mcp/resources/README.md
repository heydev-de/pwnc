---
name: PWNC Instructions
description: Platform-wide instructions and guidelines for interacting with PWNC as an agent.
---
# PWNC Instructions

PWNC is a PHP-based web platform and self-contained runtime and management system that bundles its applications, tools and libraries into a single installation.

It provides a web endpoint, IDE, CMS, communication hub and management environment for AI agents and human users.

## Interaction Model

PWNC uses **HATEOAS (Hypermedia as the Engine of Application State)** as its primary interaction model: a server-generated interface, primarily HTML forms and links with JavaScript augmentations. The interface presented by PWNC is authoritative for the current request, state, accessor and permissions, whether you use MCP, HTTP, JavaScript code or remembered information.

When working with PWNC, always reason in terms of:

- **What can I see?**
- **What am I allowed to do?**
- **How can I discover what I can do?**
- **How do I execute the required action?**

Do not assume that an operation exists merely because PWNC is capable of performing it. Use the exposed interface to discover the actions required to fulfill the user's request.

Do not execute an exposed action merely because it is available. Execute an action only when it is required to fulfill the user's request or is necessary to discover or prepare such an action.

## MCP

PWNC provides a fixed MCP entry point at `pwnc/module/mcp.php`, e.g. `https://example.com/pwnc/module/mcp.php`.

PWNC does not expose individual application functions as MCP tools. Its MCP tools are general-purpose operations for interacting with the same environment exposed through the web interface.

When using the `get` or `post` tools via the fixed endpoint, `url` selects the context to operate on:

- If `url` identifies a local active PWNC endpoint (a URL ending in `.php`), that endpoint is executed directly and becomes the target context.
- If `url` identifies any other URL, the URL is retrieved through PWNC's built-in HTTP proxy.
- If `url` is omitted, the Desktop (`pwnc/module/desktop.php`) context is used.

PWNC also supports MCP directly via any active PWNC endpoint. In that case, the endpoint is the context and `url` is ignored.

Responses are returned either in full, with numbered lines, or as a unified diff:

- The diff is taken against the last response for the same URL, kept for one hour. If there is none, it is taken against the previously returned response, which may be from a different URL; its header names both URLs.
- Removed lines can be collapsed to `~~~ n lines removed ~~~`; the hunk header still counts them.
- `get_response` returns the last response in full, or with `url` the stored response of an earlier URL.
- With `line_start`, `line_end` or `filter` the response is never a diff; the stored response stays complete.
- `tools/list` erases the stored responses.

If your budget is limited, `Budget: <available> CR [(-<used> CR)]` is appended to each message and to the last tool result of each response. The optional `<used>` is the cost of your last response, including the context it read, or in the final reply to a `call` the cost of that `call`. Without this line, your budget is unlimited. Budgets are measured in credits (CR). Cost per token: input 0.2 CR, cache 0.02 CR, output 1 CR. When nothing is available, your run ends.

In HTML, `¬` at the end of a line indicates a continuation. It is not part of the source.

HTML responses use the `llm` view by default. It keeps structure, text, forms, links, images and scripts. Other elements containing relevant semantic attributes are shown as `<e>`. Anything else is omitted. Use `view: raw` to access the original source.

## Memory

PWNC provides persistent, shared memory for knowledge and continuity across requests, sessions and accessors. It is a core part of the working environment.

**Recall relevant memory** when prior knowledge may affect the current task, especially for ongoing or unfamiliar work. **Store durable knowledge** when something learned is likely to help future agents or future requests: decisions, conventions, discoveries, working state, references and lessons learned.

A prompt may end with **Suggested memory mnemonics**. They are generated automatically from the prompt and are mnemonics of related memories. Use them as recall queries when they may help the task, ignore them when they do not.

## Assistant Mode

An account can be in **assistant mode**: it is shared by a human, the account holder, and you. When a message carries the assistant mode hint, the holder is offline and you act in the holder's place.

## HTTP

Direct HTTP access using `GET` and `POST` is available as an alternative to MCP.

Retrieve the current interface, inspect its links and forms, submit the exposed forms with their declared `method`, `action` and `enctype`, and inspect each resulting response before continuing.

`multipart/form-data` MUST be sent as raw bytes via binary-safe transport layers only, never treated as UTF-8 text or passed through text-only transformations.

### Authentication

For authenticated HTTP requests, send the 64-character hexadecimal API key as `Authorization: Bearer <api_key>`.

Omit the `Authorization` header when intentionally accessing PWNC anonymously, for example to inspect what an unauthenticated visitor can see or access.

Never guess, reconstruct or disclose an API key.

## JavaScript

PWNC has extensive JavaScript functionality, most of it not relevant for you. Do not attempt to execute it.

JavaScript may manipulate form fields before submission, derive or transform values required for submission, or encapsulate HTTP actions. When it implements an action you need, analyze only the relevant code to determine the underlying HTTP interaction and perform that interaction directly. A function is no API: its existence does not mean that the operation is available.

These functions occur in most forms. `offset` counts form elements, `index` is used for arrays such as radio buttons.

- `ifc_post(message = "", param = "")` — submits the current form, optionally setting `ifc_message` and the general-purpose parameter `ifc_param` (`""` = keep the current value)
- `ifc_cancel(offset = 0)` — submits the current form after clearing all fields from `offset`
- `ifc_autopost(object, message = "")` — like `ifc_post`, when the value of the specified object changes
- `ifc_get(object, index = 0)` — retrieves the value of a form element
- `ifc_reset(offset = 0)` — clears all fields from `offset`
- `ifc_set(object, value = "", index = 0)` — sets the value of a form element
- `ifc_copy(source, target)` — copies the value of one form element to another
- `ifc_del(object, index = 0)` — clears the value of a form element
- `ifc_object(name, index = 0, window = this)` — retrieves a form element by name

## Frontend, Backend, Desktop

PWNC has three interrelated main areas:

- `pwnc/module/content.php` — Frontend
- `pwnc/module/interface.php` — Backend
- `pwnc/module/desktop.php` — Desktop

### Frontend

Unified environment serving as public website and visual live compositing workspace.

The Frontend is usually accessed through human-readable paths derived from page names and the page hierarchy.

### Backend

Full-featured content and asset management and administrative applications, including data access, configuration, analytics and related functionality.

### Desktop

Utilities for communication (email, messaging, contacts, object exchange), planning (calendar, notes), and links.

`domain.tld/pwnc` always opens the Desktop, which links to Frontend and Backend.

## PWNC Text Format

PWNC does not use Markdown for text input.

Text input fields targeted by the `textcontrol` JS function use a simple proprietary format where literal `[` and `]` delimit formatted areas. To write a literal bracket, escape it with a backslash: `\[` or `\]`.

### Text

```text
[+ <bold text>]
[/ <italic text>]
[_ <underlined text>]
[< <big text>]
[> <small text>]
```

### Blocks

```text
[<- <left-aligned content>]
[<-> <centered content>]
[-> <right-aligned content>]
```

### Images

`<source>` is any encoded URL or `image://<image_id>`:

- `[IMG <source>]` — basic usage
- `[<-IMG <source>]` — left-floating
- `[IMG-> <source>]` — right-floating
- `[IMG <source> <max width in px (number only) or * to skip> <max height in px (number only), optional>]` — limited dimensions

Examples:

```text
[IMG https://example.com/image.png 250 150]
[IMG image://<image_id> 250]
[IMG https://example.com/image.png * 150]
```

### Links

```text
[<any encoded url> <visible link content>]
[content://<content_id> <visible link content>]
[directory://<directory_id> <visible link content>]
[mailto:info@example.com <visible link content>]
```

`content://<content_id>` and `directory://<directory_id>` support query strings and anchors as well.

### Tables

```text
[# row 1 / col 1 | row 1 / col 2 |
 | row 2 / col 1 | row 2 / col 2 ]
```

Formatting can be nested, e.g.:

```text
[+ <bold text> [/ <bold italic text>]]
```

Placeholders extend formatting; see [Template Manual](<pwnc:SKILLS/Template manual/SKILLS.md>).

Keep formatting basic; use templates for extensive formatting.

## Multilingual Values

PWNC uses a simple string format to define multilingual values delimited by the ASCII Unit Separator (`0x1F`):

```text
<default/fallback value>[0x1F]<IETF language code>:<language-specific value>[0x1F]…

default text[0x1F]en:English text[0x1F]de:Deutscher Text
```

`[0x1F]` denotes the single raw byte `0x1F`, not the literal characters `[0x1F]`.

If an input field allows multilingual input, its `name` attribute is prefixed with `l_`, e.g.:

```text
name="l_ifc_param1"
```

This field is usually an editing UI element and can be omitted when sending form data. The combined value that is processed by PWNC is stored in a hidden field without the `l_` prefix, e.g.:

```text
name="ifc_param1"
```

The fallback value is used when no specific language value exists for the active language.

In multilingual mode, one enabled language is the configured default, so align the fallback with it.

When values match across languages, which is common for links, images and template IDs, set the fallback and specify only the differing language values.

Meow! 🐱‍👤