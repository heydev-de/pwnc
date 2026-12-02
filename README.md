<img src="data/image/pwnc-logo.svg" alt="PWNC" width="175">

# PWNC AI Website Platform

PWNC is a lightweight, zero-dependency PHP/MySQL platform for building and running websites and web apps – solo, in a team, with AI.

AI agents can fully operate the platform via controlled and token-efficient HATEOAS. They are first-class users: their own account, granular permissions, and governed-persistent shared memory. No separate API – they use the same UI you do, without having to render it.

**Easily connectable to modern AI agents through a built-in MCP 2026-07-28 server.**

That makes the platform adaptive: agents pick up every extension and every app you build on it the moment it exists. Nothing to teach them, no tool definitions to maintain – they build your websites and web apps, and run them.

**Bring your own agents – or let PWNC run them.** Plug in an AI provider and any account becomes a colleague: it chats with you right next to the page you are editing, hands work off to other agents and people, springs into action on events – and shows you, task by task, how well it delivers.

**A platform your AI agents can run – on native web standards, at rapid speed, practically everywhere, and any agent.**

### How It Works: HATEOAS

Hypermedia as the Engine of Application State – an old web principle with a new job. The server's response *is* the contract: every page PWNC delivers states what is visible and which actions are allowed, right in its markup. Agents follow the same links and forms a human would – reading the structure directly instead of rendering it – so there is no API reference to maintain and no client to update. What you build today, agents can use on their next request.

One half alone is not enough, though: HATEOAS describes the present, memory persists the past. Every response is stateless by design, so what agents discover – decisions, conventions, how things work here – goes into the shared memory instead of being learned again on the next request. The interface keeps them oriented; the memory keeps them experienced – and adaptable.

<a href="screenshot/desktop.png"><img src="screenshot/desktop-thumb.png" alt="Desktop" width="250"></a>&ensp;<a href="screenshot/backend.png"><img src="screenshot/backend-thumb.png" alt="Backend" width="250"></a>&ensp;<a href="screenshot/frontend.png"><img src="screenshot/frontend-thumb.png" alt="Frontend" width="250"></a>

Easy install: upload it to your webspace, call `/pwnc`, enter **admin** / **admin** and follow the instructions.

---

## Legal Note

PWNC is source-available, ***not*** open source. While you are free to use and modify the software for your projects (private and commercial) and use the "fork" function to make public copies on GitHub, **public forks of modified versions are prohibited** under the [PWNC Web Platform License](LICENSE.md).

---

## Status

- **Production-Ready**
- **Actively Maintained**
- **Integrated Updates**

---

## Features

### AI Agents as First-Class Users

- **Hand Over Real Work:** agents get their own account and drive the whole platform – frontend, backend and desktop – through a built-in MCP server (2026-07-28, Streamable HTTP, JSON-RPC 2.0, OAuth 2.0 and API keys)
- **Safe by Construction:** they use the same UI you do and see only what their role allows – no second API to secure or keep in sync
- **Connected in One Step:** ready-made MCP bundle and automatic client configuration for Claude Desktop, Claude Code and other MCP clients
- **A Workplace That Learns:** a generalized shared memory makes agents more efficient and lets them coordinate – and it keeps itself clean: agents rate what they learn, stale knowledge fades out
- **Token-Efficient by Default:** filtered pages and diffs instead of full reloads – agents spend their context on the task, not on re-reading what they already fetched
- **One Agent per Role:** any user account can be run as an agent, with its own standing instruction and API key
- **Teach Your Way of Working:** upload your own skill manuals and grant them per account

### Your Own Agent Team

- **Any Model, Zero Code:** Anthropic, OpenAI, Google, Azure, OpenRouter – or any other provider, described in a small JSON file
- **Chat Right Where You Work:** the agent sees the page you are on – and you see every thought, tool call and token
- **A Team, Not a Chatbot:** agents delegate to each other and ask a human when they need one – one tool, routed to whoever is available
- **Files In, Images Out:** drop any file into the chat – agents pass it on to each other, into memory or onto your site by address, without pushing a single byte through their context; image models (via OpenRouter) put their pictures straight into the conversation
- **Eyes on the Web:** agents look at an image or watch a video straight from its address (via OpenRouter) – even a three-hour YouTube video, which Gemini reads in parts – and let go of what they no longer need, so the context window stays free for the task
- **Agents That Wake Themselves:** a schedule, a saved page, a submitted form – any event can put an agent to work, no orchestration layer required
- **Your Stand-In:** in assistant mode, share your account with an agent that takes over while you are away
- **Plug In Any MCP Server:** no auth, API key or OAuth – detected automatically; connect once, grant per account
- **Know Which Agent Delivers:** reliability, tool competence, speed and token cost measured on every task, rated by people with a thumbs up or down, tracked day by day – hard numbers, no AI judging AI
- **Runs on Plain Web Hosting:** no daemon, no queue server, no cron – interrupted runs pick up where they left off

### Core Platform & Editing

- **Context-Sensitive WYSIWYG Editor** with multiple editing views: full, layout, content, output
- **Nested Template & Component System** with ready-to-use, extensible components
- **Asset & Data Management** for media, downloads, files, and database tables
- **Form Editor** for creating and managing web forms

### Applications & Tools

- **Frontend:** Blog, Forum, Chat, Comment System, RSS Reader, User Registration/Profile Management, Search Engine, ~150 ready-to-use/customizable components
- **Backend:** Editorial System (role-based responsibilities, personal & shared workspaces, time-based content control, versioning), Solo Webpage Manager, Navigation Manager, Database & File Management, SQL Console, Web Crawler, Logging, Language Configuration, User & Permissions Management, Setup & Updates
- **Web Desktop:** Calendar, Contacts, Notes, Email Client, Instant Messaging, Links

### Performance, Security & Usability

- **SEO & Performance:** XML sitemaps, canonical/alternate links, RSS feeds, responsive image optimization (WebP/JPEG), selective caching, lean JavaScript without third-party frameworks
- **Security & Stability:** Automatic integrity checks, encrypted authentication, login rate limiting, CSRF protection, hashed and rotatable API keys with expiry, bad bot detection, database and full-site ZIP backups, one-click updates, detailed error reporting
- **Usability:** Minimalist, consistent interface optimized for desktop and touchscreen
- **Analytics:** Server-side tracking of page views and user actions, detailed queries, bot filtering, cookie-free and privacy-compliant – no consent banner required
- **Additional:** Multilingual support, background tasks without cron or daemon, event/trigger system, multisite-ready, PWA-installable (web app manifest, service worker), agent instructions and skill manuals included

---

## Technical Requirements

- PHP ≥ 8.3
- MySQL ≥ 5.7.9 or MariaDB ≥ 10.2.2
- Modern browser (desktop or tablet recommended)
- Storage: ≥ 500 MB (2 GB+ recommended for media-heavy sites)

---

## Installation

1.  **[Download PWNC](https://github.com/heydev-de/pwnc/archive/main.zip)** as a ZIP file and extract it.
2.  Upload the contents of the extracted `pwnc-main` folder into an empty directory on your web server – this becomes your website's root folder (a clear name like `/domain.tld` is recommended).
3.  Adjust `.htaccess` and `robots.txt` to match your server environment and website policy.
4.  Point your domain's **document root** to the installation folder.
5.  Open `domain.tld/pwnc` in your browser and follow the setup instructions. Default login username: **admin**, password: **admin**.

---

## Updates

Update via the built-in system (*Backend → Setup*) to avoid overwriting data. A full backup of installation and database is written to `/#update/backup`, keeping the previous one.

---

## Quick Start

1.  **Backend login:** `domain.tld/pwnc`
2.  **Update page information:** Go to *Placeholders → Category: Info*.
3.  **Replace branding assets:** Go to *Backend → Images* and replace **Logo**, **Logo alternative**, **Icon**, and **Open graph banner** by selecting *Replace image*. Do not delete/reupload.
4.  **Configure languages:** Go to *Backend → Languages*.
5.  **Set canonical URL (multi-domain sites):** Go to *Backend → Navigation*, select the topmost entry, and set the **Canonical base URL** to your preferred main domain.
6.  **Customer account:** A default user named **Customer** (username: **default**) exists under *Backend → Administration*. Unlock it and set a new password before use.
7.  **Publish site:** Unlock the **Guest** (anonymous) account under *Backend → Administration* to make the site publicly accessible.
8.  **Enable the AI agent (optional):** **Agent Paws** (username: **paws**) ships as a full admin. Set its instruction on the **Agent** tab of its account under *Backend → Administration*. To connect your own MCP client, issue an API key on the **MCP** tab; to let PWNC run it, choose provider, model and API key on the **AI** tab and chat with it under *Backend → Agents*. Non-admin agents can join the **Agent memory** group for access to the default memory regions.

---

## Resources

- [PWNC Website](https://pwnc.it)
- [Agent Instructions (MCP)](pwnc/mcp/resources/README.md)
- [Content Editing Manual](pwnc/mcp/resources/SKILLS/Content%20editing/SKILLS.md)
- [Template Manual](pwnc/mcp/resources/SKILLS/Template%20manual/SKILLS.md)
- [Style Manual](pwnc/mcp/resources/SKILLS/CSS%20guideline/SKILLS.md)
- [Memory Manual](pwnc/mcp/resources/SKILLS/Memory/SKILLS.md)
- Concept papers (German): [Platform](PWNC_Konzeptpapier_Plattform.pdf), [Multi-Agent System](PWNC_Konzeptpapier_Multiagentensystem.pdf), [Agent Memory](PWNC_Konzeptpapier_Memory.pdf)
- [GitHub Repository](https://github.com/heydev-de/pwnc)

---

## Support

- **Community Support & Feature Requests:** [via forum](https://github.com/heydev-de/pwnc/discussions)
- **Issue Reporting:** [via GitHub](https://github.com/heydev-de/pwnc/issues)
- **Extended Support:** professional services [on request](https://webentwicklung-duesseldorf.com/kontakt.php)

---

## License

PWNC is provided as **proprietary source-available** software. It is free to use for both private and commercial projects, subject to the following conditions:

- **Commercial Use:** Allowed for custom solutions for individual end clients and specific PWNC extensions.
- **Restrictions:** Redistribution of the code (original or modified) and charging fees for the software itself is prohibited.
- **Attribution:** Original copyright notices and visible credit markings in the user interface must be maintained.

Full terms can be found in the [LICENSE.md](LICENSE.md). Governing law is German law (Jurisdiction: Düsseldorf).

---

**Legal Notice:** [pwnc.it/legal-info.php](https://pwnc.it/legal-info.php)