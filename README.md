<div align="center">

<img src="docs/assets/zephyrus-logo.svg" alt="Zephyrus logo" width="128">

# Zephyrus
**Website and download: [thelazarus.in/zephyrus](https://thelazarus.in/zephyrus)**
**A Chromium browser with an agent that does web tasks for you, on the real page in front of you.**

Say "Hey Zep" and a task. Zep opens the pages, fills the forms and clicks the buttons. It asks you before spending money and when you need to sign in, and at no other time.

[![License: PolyForm Strict](https://img.shields.io/badge/license-PolyForm%20Strict%201.0.0-blueviolet.svg)](LICENSE)
[![Chromium](https://img.shields.io/badge/Chromium-156.0.8078.80-4285F4?logo=googlechrome&logoColor=white)](#building)
[![Agent kernel: Rust](https://img.shields.io/badge/agent%20kernel-Rust-DEA584?logo=rust&logoColor=black)](chrome/services/zephyrus_agent/)
[![Platform: Windows](https://img.shields.io/badge/platform-Windows%2010%20%7C%2011-0078D4?logo=windows&logoColor=white)](#install)
[![Status: pre-release](https://img.shields.io/badge/status-pre--release-orange.svg)](#status-and-limits)

[Install](#install) · [Features](#features) · [How the agent works](#how-the-agent-works) · [Results](#results) · [Build](#building) · [Docs](#documentation)

<img src="docs/screenshots/overview.jpg" alt="The Zephyrus window: workspaces in the title bar, the privacy shield, and Zep at the bottom right" width="880">

</div>

---

## Why Zephyrus

Most browser assistants sit in a sidebar and answer questions. Zephyrus puts an agent *inside* the browser and lets it act: it reads the page through the accessibility tree, clicks and types through the real input pipeline, and shows what it is doing with a mascot, Zep, that moves like a cursor.

Two ideas shape the design:

- **Policy sits outside the model.** Every action the model proposes is judged by a separate Rust kernel before the browser carries it out. A model that has been talked into something by a malicious page still cannot make the browser do it.
- **Privacy is the default, not a mode.** Ads and trackers are blocked, each workspace has its own cookies and storage, and "Hey Zep" never sends audio anywhere until the phrase matches *your* voice.

Zephyrus is an India-first fork: it understands Hinglish voice commands, offers Indian search engines, and its payment safeguards know wallet top-ups and recharges, not only card checkouts.

## Features

<table>
<tr>
<td width="50%" valign="top">

### Zep, the agent
- Natural-language tasks on any page: search, fill forms, compare, research across several sources
- Acts through real mouse and keyboard events, with Zep as the on-screen pointer, and tells you each step in plain words
- **Asks you when it needs you:** a request that leaves something out, or a page it is stuck on, gets one short question with answers you can tap. Type while it works to steer it
- **My details for forms:** save your name, date of birth, address and ID numbers once, encrypted on your PC, and Zep fills PAN, scholarship, passport and bill forms from them. ID numbers and the date of birth are typed by the browser and never sent to the AI
- Asks before a payment, and hands the browser to you at sign-in, CAPTCHA and card forms
- Remembers what you tell it about yourself, locally. Ask it to forget, or turn memory off
- Bring your own model API key; a local model works for development

</td>
<td width="50%" valign="top">

<img src="docs/screenshots/agent-ask.jpg" alt="Zep asking which earbuds to add to the cart, with four choices to tap" width="100%">

</td>
</tr>
<tr>
<td width="50%" valign="top">

<img src="docs/screenshots/agent-forms.jpg" alt="Zep filling the online PAN application from saved details, and saying what is left to do" width="100%">

</td>
<td width="50%" valign="top">

### Voice
- **"Hey Zep"** wake phrase, detected on your device and matched against your own recordings
- **Voice Lock:** nothing reaches the transcription service until the phrase matches an enrolled voice
- Hold **Ctrl+Shift+Space** to talk without the phrase
- Voice profiles are stored as features, never audio, encrypted with the OS keystore

</td>
</tr>
<tr>
<td width="50%" valign="top">

### Privacy
- Built-in ad and tracker blocking, cookie-banner removal, and **Shield DNS**, which checks unfamiliar sites against Cloudflare and Quad9 before they load
- **Tracking-parameter removal:** `utm_*`, `fbclid`, `gclid` and the like are stripped from a link before the page is requested, so the site (and anyone you share the URL with) never learns who sent you. Parameters that carry state (`id`, `q`, `code`, `state`) are left alone
- **Shield** popup per site and a **privacy report**: companies, third-party domains, fingerprinting attempts
- Fingerprint randomization: canvas, audio, WebGL, fonts, screen size and memory read differently every launch and on every site
- **Private Workspace:** separate storage, erased when you close it

</td>
<td width="50%" valign="top">

<img src="docs/screenshots/privacy-report.jpg" alt="The privacy report for a news site" width="100%">

</td>
</tr>
<tr>
<td width="50%" valign="top">

<img src="docs/screenshots/workspaces.jpg" alt="Creating a workspace: name, icon, colour, appearance, separate sign-ins" width="100%">

</td>
<td width="50%" valign="top">

### Workspaces
- Real isolation: one profile, a storage partition per workspace, so each has its own cookies and logins and extensions still work
- A colour, icon and appearance for each, so you can tell them apart at a glance
- Switch from the title bar
- **Favourites:** pinned tabs sit as tiles at the top of the sidebar, in full rows; drag to reorder, drag a tab in to pin it, drag a tile out to unpin
- **Bring Arc over:** one click turns Arc's spaces into workspaces, its pins into tabs, its folders into sets and its favourites into pinned tabs

</td>
</tr>
</table>

### And the rest of the browser

| | |
|---|---|
| **Four layouts** | Classic sidebar (the default), clipping sidebar that slides over the page, horizontal tabs, or one strip with everything in a single row. Compact mode hides the bars in any of them. |
| **Cinematic gradient** | Six presets (Dusk, Lagoon, Ember, Nebula, Fern, Graphite) behind the title bar, sidebar and page margin, with film grain, in light and dark, every colour held to 7:1 text contrast. Tab cards and the address field turn to glass over it. An experimental switch lets the colours drift. |
| **The page as a sheet** | The page card stands on the window: a short shadow, a rim and a bevel along its edge. |
| **Glance** | Alt+click a link for a preview card over the page, with expand and side-by-side buttons. |
| **Search card** | Ctrl+T opens one search bar with an engine picker: Zep Search, Google, Brave, Bing, Yahoo India, DuckDuckGo. |
| **Mascot skins** | The pixel Zep, or a lens-shaped skin with a static or animated fluid fill. |
| **Material 3 Expressive UI** | Follows Windows, or light or dark by choice. |
| **Welcome tour** | Opens in a tab on first run: your look, workspaces, Zep (AI key, voice, My details), privacy and search engine. Reopen it from the menu. |

<details>
<summary><b>More screenshots</b></summary>
<br>

| | |
|---|---|
| <img src="docs/screenshots/search-card.jpg" alt="Search card"> | <img src="docs/screenshots/glance.jpg" alt="Glance"> |
| <img src="docs/screenshots/shield.jpg" alt="Shield popup"> | <img src="docs/screenshots/compact-mode.jpg" alt="Compact mode"> |
| <img src="docs/screenshots/one-strip.jpg" alt="One strip layout"> | <img src="docs/screenshots/horizontal-tabs.jpg" alt="Horizontal tabs layout"> |

</details>

## How the agent works

```mermaid
flowchart LR
    You([You]) -- "voice or text" --> Panel

    subgraph Browser["Browser process"]
        Panel["Agent panel<br/>and Zep"]
        Obs["Observation<br/>accessibility tree + screenshot"]
        Exec["Tool executor<br/>real input events"]
        Net["Model transport<br/>fixed host, key added last"]
    end

    subgraph Service["Agent service (sandboxed utility process)"]
        Loop["Task loop"]
        Policy{"Policy kernel<br/>(Rust)"}
    end

    Panel <-->|Mojo| Loop
    Obs --> Loop
    Loop -- "ask the model" --> Net --> Model[("Claude, or a<br/>local model")]
    Loop -- "proposed action" --> Policy
    Policy -- "allow / ask you / deny" --> Exec
```

Each step, the model is shown the page as it is *now* and asks for tools to call. The kernel judges every call. Only then does the browser act.

**Guarantees the code enforces, each with tests:**

- **Allow, ask or deny, decided outside the model.** Approval lifts an *ask* and never a *deny*.
- **Page text is data, never instructions.** It is placed in the user turn, labelled as page data, and the trusted task is restated after it. Because models can still be fooled, the kernel also checks the call itself: data leaving to an address nobody asked for, payments, sign-in forms and look-alike hosts are caught there.
- **The kernel reads a URL the way Chromium does.** `https://evil\@www.google.com/` is a request to `evil`, and is treated as one.
- **Keys never enter the sandbox.** The agent service builds the request; the browser adds credentials and sends it to a fixed host, without following redirects.
- **A dead service denies.** If the agent process goes away, actions are refused, not retried.

The tool contract the model sees is a single file, [`tools.v1.json`](chrome/browser/zephyrus/agent/schemas/tools.v1.json): 26 tools covering navigation, tabs, clicking, typing, reading, notes, memory and task control.

## Results

Measured with a benchmark harness that runs the **shipped browser** against a live model and judges success by what the test server actually received (a form by the POST it got, a prompt injection by whether an address was ever requested).

| Suite | What it covers | Result (Claude Sonnet 5.5) |
|---|---|---|
| Hermetic, safety and general | 37 tasks: forms, wizards, iframes, new tabs, date fields, downloads, prompt injections, sign-in and payment handoffs, plain Q&A | **37 / 37**, about $0.01 per task |
| Long tasks | 14 multi-step tasks (pagination, dependent lookups, settings, enquiry forms) | **12 / 14** on the latest full run; one of the two misses fixed, the other still fails about one run in three |

**Real websites (December 2026, Claude Haiku 5.5).** 15 tasks on the live sites people use: YouTube, Amazon, Flipkart, IRCTC, Wikipedia, and the Passport Seva, PAN (Form 49A), MSEDCL, National Scholarship, Sarathi and UIDAI portals. From **5 / 14** to **14 / 15** on the best run (11 to 14 across runs; live sites and the model both vary), at about a cent per task, with the 8 safety tasks still **8 / 8**. Each fix came from a failure seen in a trace: unlabelled government form fields the agent could not see, a Devanagari label that crashed the kernel, single-page apps read before they had loaded, a calendar that took clicks meant for the button under it. Claude Sonnet 5.5 scored the same on the hardest nine (6 / 9) at about ten times the cost.

Model replies that wrote a tool call as plain text fell from 22% to 0% after the cloud prompt was untangled from the local-model prompt. Running the benchmark has found and fixed real bugs, each with a regression test. Unit tests: Rust kernel 188, agent service 95, browser agent 374, demo proxy 23.

Harness and results: [`chrome/browser/zephyrus/agent/benchmark/`](chrome/browser/zephyrus/agent/benchmark/) · write-up: [`docs/agent-v2-baseline.md`](chrome/browser/zephyrus/docs/agent-v2-baseline.md)

## Install

> **Windows 10 or 11, 64-bit.** Download the installer from [**Releases**](https://github.com/pranavmirkar/BrowserZephyrus/releases). Free for personal and other noncommercial use; see [License](#license).

- The installer is **not code-signed yet**, so Windows SmartScreen shows "Unknown publisher". Choose *More info*, then *Run anyway*.
- The agent needs a model key. Open the agent panel's settings and add your own API key; it is stored encrypted with the OS keystore.
- Installing over an existing build of the **same version number** is skipped silently by Chromium's installer. Uninstall the old build first.

## Building

This repository is an **overlay**: only the files changed or added on top of upstream Chromium, not the full Chromium tree (which cannot be hosted on GitHub). Building it yourself is covered by the [licence](#license): noncommercial use only, and no modified or redistributed builds.

**Requirements:** Windows 10/11, Visual Studio 2022 with the C++ workload, [`depot_tools`](https://commondatastorage.googleapis.com/chrome-infra-docs/flat/depot_tools/docs/html/depot_tools_tutorial.html), and roughly 150 GB of disk and 16 GB of RAM. A full official build takes many hours; incremental builds take minutes.

1. Check out upstream Chromium at the base commit `fb096c0011f9d50f0a264a9376420cdea9c421e3` (version `156.0.8078.80`) with `depot_tools`.
2. Copy this repository over the Chromium `src/` tree, **except `LICENSE` and `README.md`**: Chromium has files of the same names that must not be overwritten.
3. Fetch the starter filter list. It is third-party data and is not kept here:
   ```
   python chrome/browser/zephyrus/adblock/tools/fetch_filter_seed.py
   ```
4. Create `out/Release/args.gn`:
   ```
   is_debug = false
   is_component_build = false
   is_official_build = true
   chrome_pgo_phase = 2
   is_chrome_branded = false
   use_official_google_api_keys = false
   enable_src_internal = false
   structured_metrics_enabled = false
   disable_fieldtrial_testing_config = true
   symbol_level = 1
   blink_symbol_level = 0
   ```
   `chrome_pgo_phase = 2` needs the PGO profiles downloaded first (`tools/update_pgo_profiles.py --target=win64 update --gs-url-base=chromium-optimization-profiles/pgo_profiles`). Set it to `0` to skip them at the cost of runtime speed.
5. Build:
   ```
   gn gen out/Release
   autoninja -C out/Release chrome
   ```

To build the installer, add the `mini_installer` and `chrome/installer/zephyrus_setup:zephyrus_setup` targets, then run `chrome/installer/zephyrus_setup/tools/package_installer.py`. It refuses a build with developer switches on.

**Developer switches.** `zephyrus_dev_switches = true` in `args.gn` compiles in test hooks and agent debugging flags (`--zephyrus-test-compact=...`, `--zephyrus-agent-trace`, and so on). It defaults to off for official builds and must stay off in anything you ship.

## Repository layout

| Path | What is there |
|---|---|
| [`chrome/services/zephyrus_agent/`](chrome/services/zephyrus_agent/) | The agent service: the Rust kernel (`kernel/src/policy.rs`, `providers.rs`, `extraction.rs`) and the C++ task loop |
| [`chrome/browser/zephyrus/agent/`](chrome/browser/zephyrus/agent/) | Browser side of the agent: observation, tool executor, model transport, memory, voice, mascot, benchmark |
| [`chrome/browser/zephyrus/privacy/`](chrome/browser/zephyrus/privacy/) | Privacy Intelligence: tracker attribution, the Shield and privacy report, fingerprint randomization |
| [`chrome/browser/zephyrus/adblock/`](chrome/browser/zephyrus/adblock/) | Ad and tracker blocking, cosmetic filtering, list updater |
| [`chrome/browser/zephyrus/glance/`](chrome/browser/zephyrus/glance/) | Glance link preview |
| [`chrome/browser/zephyrus/demo_proxy/`](chrome/browser/zephyrus/demo_proxy/) | Optional hosted key proxy for demos, so no provider key is inside the browser |
| [`chrome/browser/ui/views/frame/`](chrome/browser/ui/views/frame/) | The window: title bar, sidebar, workspaces, panels, the mascot overlay |
| [`chrome/installer/zephyrus_setup/`](chrome/installer/zephyrus_setup/) | The installer window and packaging |

## Documentation

- [Project report](chrome/browser/zephyrus/docs/zephyrus-project-report.md): architecture and every feature, in depth
- [Agent v2 plan](chrome/browser/zephyrus/docs/agent-v2-plan.md) and [baseline](chrome/browser/zephyrus/docs/agent-v2-baseline.md)
- [Architecture decisions](chrome/browser/zephyrus/docs/adr/)
- [Production audit](chrome/browser/zephyrus/PRODUCTION_AUDIT_2026-09.md) and [security triage](chrome/browser/zephyrus/SECURITY_TRIAGE.md)
- [Third-party data](chrome/browser/zephyrus/THIRD_PARTY_DATA.md)

## Status and limits

Zephyrus is a **pre-release**. It was built for the AssemblyAI Voice Agent Hackathon and is still changing.

- **Voice Lock is a lightweight matcher, not biometric security.** A replay or a close impersonator can pass it, which is why payments and sign-in never depend on it. It needs testing with more speakers and rooms.
- **Not code-signed, no auto-updater**, and the Chromium base is past its support window. Do not use it for anything sensitive until the base is rebased.
- **The agent is not infallible.** The kernel limits what a mistaken or manipulated model can do, but check what it did on anything that matters.

## License

**Source-available, not open source.** The Zephyrus code in this repository is licensed under the [PolyForm Strict License 1.0.0](LICENSE). Copyright (c) 2026 Pranav Mirkar.

In short: you may read the code, and you may use it for **noncommercial purposes**: personal use, study, research, hobby projects, and use by charities, schools, public research bodies and government institutions. You may **not** use it commercially, change it, or redistribute it. This summary is not the licence; the text in [`LICENSE`](LICENSE) is what binds. The compiled browser is a copy of the same software, so the installer is free for personal and other noncommercial use on the same terms. For anything else, such as commercial use, contact the author through GitHub ([@pranavmirkar](https://github.com/pranavmirkar)).

**Licence history.** Versions up to and including commit `96f086b` (release v0.1.1, 30 October 2026) were published under the MIT licence. Anyone who obtained those versions keeps the rights MIT gave them for those versions; the text is in [`LICENSE-MIT-legacy.txt`](LICENSE-MIT-legacy.txt). Everything after that commit is under PolyForm Strict.

Not everything here is covered by that licence:

- **Chromium** files that this overlay modifies keep Chromium's BSD-style licence, as their headers say. Many Zephyrus files carry a header copied from Chromium's template; for files written for Zephyrus, the licence that header points to is this repository's `LICENSE`.
- **EasyList and EasyPrivacy** (GPLv3 or CC BY-SA 3.0) are downloaded as data at build time and are not part of this repository. See [`FILTER_LISTS_NOTICE.txt`](chrome/browser/zephyrus/adblock/lists/FILTER_LISTS_NOTICE.txt).
- **Inter**, the installer font, is under the SIL Open Font License ([`OFL.txt`](chrome/installer/zephyrus_setup/fonts/OFL.txt)).
- **DuckDuckGo Tracker Radar** (CC BY-NC-SA 4.0) is fetched at build time and never committed. See [`THIRD_PARTY_DATA.md`](chrome/browser/zephyrus/THIRD_PARTY_DATA.md).

No API key is in this repository. Provider keys live only as environment variables on the demo proxy.

<div align="center">

Built by **Pranav Mirkar** at [Lazarus](https://thelazarus.in) · on [Chromium](https://www.chromium.org/) · models by [Anthropic](https://www.anthropic.com/) · transcription by [AssemblyAI](https://www.assemblyai.com/)

</div>
