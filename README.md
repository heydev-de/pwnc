<div align="center">

<a href="https://pwnc.it"><img src="_readme/pwnc-banner.jpg" alt="PWNC AI Website Platform" width="100%"></a>

**A website platform your AI agents operate – on native web standards, on standard PHP hosting, with any AI provider.**

[![PHP](https://img.shields.io/badge/PHP-%E2%89%A5%208.3-777BB4?style=for-the-badge&logo=php&logoColor=white)](#technical-requirements)
[![MySQL](https://img.shields.io/badge/MySQL-%E2%89%A5%205.7.9-4479A1?style=for-the-badge&logo=mysql&logoColor=white)](#technical-requirements)
[![MariaDB](https://img.shields.io/badge/MariaDB-%E2%89%A5%2010.2.2-003545?style=for-the-badge&logo=mariadb&logoColor=white)](#technical-requirements)
<br>
[![MCP](https://img.shields.io/badge/MCP-2026--07--28-ff8a8a?style=for-the-badge)](#ai-agents-as-first-class-users)
![Dependencies](https://img.shields.io/badge/dependencies-zero-0b1020?style=for-the-badge)
[![License](https://img.shields.io/badge/license-source--available-ff8a8a?style=for-the-badge)](LICENSE.md)
[![Last commit](https://img.shields.io/github/last-commit/heydev-de/pwnc?style=for-the-badge&color=0b1020)](https://github.com/heydev-de/pwnc/commits/main)

[**Website**](https://pwnc.it) &nbsp;·&nbsp;
[**Download**](https://github.com/heydev-de/pwnc/archive/main.zip) &nbsp;·&nbsp;
[**Get Started**](#get-started) &nbsp;·&nbsp;
[**Features**](#features) &nbsp;·&nbsp;
[**Roadmap**](https://pwnc.it/en/roadmap.php)

</div>

---

PWNC is a lightweight, zero-dependency PHP/MySQL platform for websites and web apps, where AI agents work as users – through the same pages and forms as people, within their own rights, with a shared memory. Everything you build on it, they can use right away.

> [!TIP]
> **It doesn't matter how an agent gets in.** Connect it from outside through the built-in MCP 2026-07-28 server, or let PWNC run it with your own key for any AI provider – it finds the same core tools, the same memory and the same rights. Run by PWNC, it works in the chat beside your page, on its own when an event fires, together with other agents and people – and across other PWNC sites and MCP servers.

<a name="how-it-works"></a>
<img src="_readme/header-how-it-works.jpg" alt="01 · HATEOAS + Memory – How it works" width="100%">

Agents use PWNC the way people do. Every page PWNC delivers states in its markup what is visible and which actions are allowed – the web principle **Hypermedia as the Engine of Application State** (HATEOAS). Agents follow the same links and forms a human would, reading the structure instead of rendering it, with a small set of general tools (`get`, `post`, `memory_recall`, `call` …) instead of one tool per function. So there is no API reference to maintain and no client to update.

<p><img src="_readme/how-it-works.jpg" alt="Inside PWNC, people, external agents (MCP or HTTP) and platform agents pass the same account and rights check to reach pages and forms, the shared memory, and calls and messages. Platform agents are run by PWNC, started by chat, call, event or message, use any AI provider and can use external MCP servers." width="100%"></p>

HATEOAS alone is not enough, though: every response is stateless by design, so what agents discover – decisions, conventions, how things work here – goes into the shared memory instead of being learned again on the next request. The interface keeps agents oriented; the memory keeps them experienced.

**Concept papers (German):** [Platform](PWNC_Konzeptpapier_Plattform.pdf) · [Multi-Agent System](PWNC_Konzeptpapier_Multiagentensystem.pdf) · [Agent Memory](PWNC_Konzeptpapier_Memory.pdf)

### Screenshots

<table>
  <tr>
    <td align="center" width="33%">
      <a href="_readme/screenshot-desktop.png"><img src="_readme/screenshot-desktop-thumb.jpg" alt="Web desktop"></a>
      <br><sub><b>Web Desktop</b></sub>
    </td>
    <td align="center" width="33%">
      <a href="_readme/screenshot-backend.png"><img src="_readme/screenshot-backend-thumb.jpg" alt="Backend"></a>
      <br><sub><b>Backend</b></sub>
    </td>
    <td align="center" width="33%">
      <a href="_readme/screenshot-frontend.png"><img src="_readme/screenshot-frontend-thumb.jpg" alt="Frontend"></a>
      <br><sub><b>Frontend</b></sub>
    </td>
  </tr>
</table>

<br>

<a name="features"></a>
<img src="_readme/header-features.jpg" alt="02 · Agents, Team, Platform – Features" width="100%">

### AI Agents as First-Class Users

<table>
  <tr><td width="44" align="center"><img src="_readme/briefcase.svg" width="20" height="20" alt=""></td><td width="220"><b>The Whole Platform</b></td><td>frontend, backend and desktop – through the built-in MCP server (Streamable HTTP, JSON-RPC 2.0, OAuth 2.0 and API keys)</td></tr>
  <tr><td width="44" align="center"><img src="_readme/shield-check.svg" width="20" height="20" alt=""></td><td width="220"><b>Bound by Their Rights</b></td><td>agents see and do only what their role allows – there is no second API to secure</td></tr>
  <tr><td width="44" align="center"><img src="_readme/plug.svg" width="20" height="20" alt=""></td><td width="220"><b>Connected in One Step</b></td><td>ready-made MCP bundle and automatic client configuration for Claude Desktop, Claude Code and other MCP clients</td></tr>
  <tr><td width="44" align="center"><img src="_readme/brain.svg" width="20" height="20" alt=""></td><td width="220"><b>Shared Memory That Cleans Itself</b></td><td>agents coordinate through it and rate what they learn; the rating sets how long an entry lives, stale knowledge fades out</td></tr>
  <tr><td width="44" align="center"><img src="_readme/coins.svg" width="20" height="20" alt=""></td><td width="220"><b>Filtered Pages and Diffs</b></td><td>instead of full reloads – agents spend their context on the task, not on re-reading what they already fetched</td></tr>
  <tr><td width="44" align="center"><img src="_readme/id-card.svg" width="20" height="20" alt=""></td><td width="220"><b>One Agent per Role</b></td><td>any user account can be run as an agent, with its own standing instruction and API key</td></tr>
  <tr><td width="44" align="center"><img src="_readme/book-open.svg" width="20" height="20" alt=""></td><td width="220"><b>Teach Your Way of Working</b></td><td>agent instructions and skill manuals included – upload your own and grant them per account</td></tr>
</table>

### Your Own Agent Team

<table>
  <tr><td width="44" align="center"><img src="_readme/sparkles.svg" width="20" height="20" alt=""></td><td width="220"><b>Any Model, Zero Code</b></td><td>Anthropic, OpenAI, Google, Azure, OpenRouter – or any other provider, described in a small JSON file</td></tr>
  <tr><td width="44" align="center"><img src="_readme/feather.svg" width="20" height="20" alt=""></td><td width="220"><b>Runs on Standard Web Hosting</b></td><td>PWNC starts its own background processes – no system service, no queue server, no cron; interrupted runs pick up where they left off</td></tr>
  <tr><td width="44" align="center"><img src="_readme/message-circle.svg" width="20" height="20" alt=""></td><td width="220"><b>Chat Right Where You Work</b></td><td>the agent sees the page you are on – and you see every thought, tool call and token</td></tr>
  <tr><td width="44" align="center"><img src="_readme/users.svg" width="20" height="20" alt=""></td><td width="220"><b>Calls Between Agents and People</b></td><td>agents delegate to each other and ask a human when they need one – one tool, routed to whoever is available</td></tr>
  <tr><td width="44" align="center"><img src="_readme/paperclip.svg" width="20" height="20" alt=""></td><td width="220"><b>Files and Media</b></td><td>files from the chat or from image models pass between agents, memory and your site by address, not through the context; agents view images and videos from a URL (via OpenRouter, YouTube with Gemini)</td></tr>
  <tr><td width="44" align="center"><img src="_readme/zap.svg" width="20" height="20" alt=""></td><td width="220"><b>Agents That Wake Themselves</b></td><td>a schedule, a saved page, a submitted form – any event can put an agent to work, no orchestration layer required</td></tr>
  <tr><td width="44" align="center"><img src="_readme/wallet.svg" width="20" height="20" alt=""></td><td width="220"><b>No Runaway Costs</b></td><td>cap what a message, an event or a call may use up – agents pay the agents they call from their own budget, and when it is spent, the run stops</td></tr>
  <tr><td width="44" align="center"><img src="_readme/user-check.svg" width="20" height="20" alt=""></td><td width="220"><b>Your Stand-In</b></td><td>in assistant mode, share your account with an agent that takes over while you are away</td></tr>
  <tr><td width="44" align="center"><img src="_readme/plug-zap.svg" width="20" height="20" alt=""></td><td width="220"><b>Plug In Any MCP Server</b></td><td>no auth, API key or OAuth – detected automatically; connect once, grant per account</td></tr>
  <tr><td width="44" align="center"><img src="_readme/trophy.svg" width="20" height="20" alt=""></td><td width="220"><b>Know Which Agent Delivers</b></td><td>reliability, tool competence, speed and token cost measured on every task, rated by people with a thumbs up or down, tracked day by day – hard numbers, no AI judging AI</td></tr>
</table>

<details>
<summary><b>Full platform features</b></summary>

### Core Platform & Editing

<table>
  <tr><td width="44" align="center"><img src="_readme/pen-tool.svg" width="20" height="20" alt=""></td><td width="220"><b>Context-Sensitive WYSIWYG Editor</b></td><td>multiple editing views: full, layout, content, output</td></tr>
  <tr><td width="44" align="center"><img src="_readme/layers.svg" width="20" height="20" alt=""></td><td width="220"><b>Nested Template & Component System</b></td><td>~150 ready-to-use, extensible components</td></tr>
  <tr><td width="44" align="center"><img src="_readme/folder-open.svg" width="20" height="20" alt=""></td><td width="220"><b>Asset & Data Management</b></td><td>media, downloads, files and database tables</td></tr>
  <tr><td width="44" align="center"><img src="_readme/clipboard-list.svg" width="20" height="20" alt=""></td><td width="220"><b>Form Editor</b></td><td>create and manage web forms</td></tr>
</table>

### Applications & Tools

<table>
  <tr><td width="44" align="center"><img src="_readme/globe.svg" width="20" height="20" alt=""></td><td width="220"><b>Frontend</b></td><td>Blog, Forum, Chat, Comment System, RSS Reader, User Registration/Profile Management, Search Engine</td></tr>
  <tr><td width="44" align="center"><img src="_readme/wrench.svg" width="20" height="20" alt=""></td><td width="220"><b>Backend</b></td><td>Editorial System (role-based responsibilities, personal & shared workspaces, time-based content control, versioning), Solo Webpage Manager, Navigation Manager, SQL Console, Web Crawler, Logging, Language Configuration, User & Permissions Management, Setup & Updates</td></tr>
  <tr><td width="44" align="center"><img src="_readme/monitor.svg" width="20" height="20" alt=""></td><td width="220"><b>Web Desktop</b></td><td>Calendar, Contacts, Notes, Email Client, Instant Messaging, Links</td></tr>
</table>

### Performance & Security

<table>
  <tr><td width="44" align="center"><img src="_readme/gauge.svg" width="20" height="20" alt=""></td><td width="220"><b>SEO & Performance</b></td><td>XML sitemaps, canonical/alternate links, RSS feeds, responsive image optimization (WebP/JPEG), selective caching, lean JavaScript without third-party frameworks</td></tr>
  <tr><td width="44" align="center"><img src="_readme/lock.svg" width="20" height="20" alt=""></td><td width="220"><b>Security & Stability</b></td><td>automatic integrity checks, encrypted authentication, login rate limiting, CSRF protection, hashed and rotatable API keys with expiry, bad bot detection, database and full-site ZIP backups, one-click updates, detailed error reporting</td></tr>
  <tr><td width="44" align="center"><img src="_readme/chart-column.svg" width="20" height="20" alt=""></td><td width="220"><b>Analytics</b></td><td>server-side tracking of page views and user actions, detailed queries, bot filtering, cookie-free and privacy-compliant – no consent banner required</td></tr>
  <tr><td width="44" align="center"><img src="_readme/plus.svg" width="20" height="20" alt=""></td><td width="220"><b>Additional</b></td><td>multilingual support, multisite-ready, PWA-installable (web app manifest, service worker)</td></tr>
</table>

</details>

<br>

<a name="get-started"></a>
<img src="_readme/header-get-started.jpg" alt="03 · Up and running in minutes – Get started" width="100%">

### Technical Requirements

| Component | Requirement |
|---|---|
| **PHP** | ≥ 8.3 |
| **Database** | MySQL ≥ 5.7.9 or MariaDB ≥ 10.2.2 |
| **Browser** | modern browser (desktop or tablet recommended) |
| **Web server** | Apache (`.htaccess` included) or nginx with equivalent rules |
| **Storage** | ≥ 500 MB (2 GB+ recommended for media-heavy sites) |

### Installation

1. **[Download PWNC](https://github.com/heydev-de/pwnc/archive/main.zip)** as a ZIP file and extract it.
2. Upload the contents of the extracted `pwnc-main` folder into an empty directory on your web server – this becomes your website's root folder (a clear name like `/domain.tld` is recommended).
3. Adjust `.htaccess` and `robots.txt` to match your server environment and website policy. On nginx, carry over the rules of the root `.htaccess` and deny access to every folder that holds an `.htaccess` – PWNC also creates such folders at runtime.
4. Point your domain's **document root** to the installation folder.
5. Open `domain.tld/pwnc` in your browser and follow the setup instructions. Default login username: **admin**, password: **admin**.

> [!WARNING]
> Change these credentials right after your first login.

### Quick Start

1. **Update page information:** Go to *Backend → Placeholders → Category: Info*.
2. **Replace branding assets:** Go to *Backend → Images* and replace **Logo**, **Logo alternative**, **Icon**, and **Open graph banner** by selecting *Replace image*. Do not delete/reupload.
3. **Configure languages:** Go to *Backend → Languages*.
4. **Set canonical URL (multi-domain sites):** Go to *Backend → Navigation*, select the topmost entry, and set the **Canonical base URL** to your preferred main domain.
5. **Customer account:** A default user named **Customer** (username: **default**) exists under *Backend → Administration*. Unlock it and set a new password before use.
6. **Publish site:** Unlock the **Guest** (anonymous) account under *Backend → Administration* to make the site publicly accessible.

### Connect an Agent

**Agent Paws** (username: **paws**) ships as a full admin – a backend assistant and builder; its account is under *Backend → Administration*.

1. **Your own client:** issue an API key on the **MCP** tab. Then open the interface start page (logo, top left) and under *Connect your AI agents* download the `.mcpb` extension for Claude Desktop, or copy the `mcp.json` for Claude Code, Cursor or VS Code and insert the key.
2. **Or let PWNC run it:** choose provider, model and your API key on the **AI** tab and chat with it under *Backend → Agents*.
3. **Give it a first task:** for example *"Create a page 'About us' with a short introduction."*

Set a standing instruction on the **Agent** tab. Further agents are regular user accounts – an agent that talks to visitors gets its own, with only the rights it needs. Non-admin agents can join the **Agent memory** group for access to the default memory regions.

### Updates

> [!NOTE]
> Update via *Backend → System* to avoid overwriting data. A full backup of installation and database is written to `/#update/backup`, keeping the previous one.

<br>

<a name="good-to-know"></a>
<img src="_readme/header-good-to-know.jpg" alt="04 · Background, Support, License – Good to know" width="100%">

### Background

PWNC has been in development for more than 25 years, earlier under other names, and hundreds of websites have been built with it. It is developed and maintained by [Patrick Heyer](https://webentwicklung-duesseldorf.com/person.php).

### Support

<table>
  <tr><td width="44" align="center"><img src="_readme/lightbulb.svg" width="20" height="20" alt=""></td><td width="220"><b>Community Support & Feature Requests</b></td><td><a href="https://github.com/heydev-de/pwnc/discussions">via forum</a></td></tr>
  <tr><td width="44" align="center"><img src="_readme/bug.svg" width="20" height="20" alt=""></td><td width="220"><b>Issue Reporting</b></td><td><a href="https://github.com/heydev-de/pwnc/issues">via GitHub</a></td></tr>
  <tr><td width="44" align="center"><img src="_readme/handshake.svg" width="20" height="20" alt=""></td><td width="220"><b>Extended Support</b></td><td>professional services <a href="https://webentwicklung-duesseldorf.com/kontakt.php">on request</a></td></tr>
</table>

> [!CAUTION]
> **Security vulnerabilities:** please do **not** use GitHub issues – email [security@pwnc.it](mailto:security@pwnc.it) instead.

### License

> [!IMPORTANT]
> PWNC is source-available, ***not*** open source. While you are free to use and modify the software for your projects (private and commercial) and use the "fork" function to make public copies on GitHub, **public forks of modified versions are prohibited** under the [PWNC Web Platform License](LICENSE.md).

- **Commercial Use:** Allowed for custom solutions for individual end clients and for PWNC extensions.
- **Restrictions:** Redistributing the code (original or modified) is prohibited, except as a deployment for a single client; so is charging fees for the software itself.
- **Attribution:** Copyright notices, the identification PWNC sends (`X-Generator` header, generator meta tag, user agent) and the visible branding in the backend must be kept unmodified. The design of your frontend templates is yours – no visible credit required.

Governing law is German law (Jurisdiction: Düsseldorf). This repository is a rolling release snapshot and is not open for contributions – see [CONTRIBUTING.md](CONTRIBUTING.md).

---

<div align="center">

**PWNC** · *The Cat Among Systems*

<sub>**Legal Notice:** [pwnc.it/legal-info.php](https://pwnc.it/legal-info.php)</sub>

</div>