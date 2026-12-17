<h1 align="center"><img src="images/readme-hero.svg" width="100%" alt="AriaTutorial · 20 chapters. Runnable examples."></h1>

<p align="center"><strong>Start with a bill splitter. Explore state, collections, async work and native views in 20 runnable chapters.</strong></p>

[简体中文](README.md)　·　[Quick start](#guide-quick-start)　·　[Chapters](#guide-chapters)　·　[Character book](#guide-character-book)　·　[Dependencies](docs/dependency-updates.en.md)

[![Source version](https://img.shields.io/badge/version-0.3.1-blue.svg)](https://github.com/dqsjqian/AriaTutorial/releases)
[![Aria](https://img.shields.io/badge/Aria-3.5.0-blue.svg)](https://github.com/dqsjqian/Aria)
[![C++](https://img.shields.io/badge/C%2B%2B-23-lightgrey.svg)](#requirements)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

## What this is

**Give everyone the power to build software of their own.** With [Aria](https://github.com/dqsjqian/Aria), write application rules once in C++23. Run them from a terminal or an automated job, then connect a platform UI only when you need one.

This tutorial puts that architectural elegance and engineering discipline into practice: from state updates to asynchronous cancellation, incremental collections, and platform adapters, you build maintainable cross-platform software in code.

This tutorial series runs through five stages — fundamentals, reactive core, collections and forms, architecture and adapters, mastery — in 20 chapters. Each chapter comes with a minimal demo that compiles, runs, and prints something. Every output block you see in the articles is real stdout from those programs.

<a id="guide-character-book"></a>

## One core, two hosts

[Character book](examples/character_book) shares identity, search, tags, persistence, upgrades and conflict handling between a headless `aria::core` CLI and an optional Qt desktop host. All domain code stays in the example.

From that directory run `python build.py` for the CLI, add `--desktop` for Qt and `--package` for deployment. Use repeated `--prefix` arguments for Aria 3.5.0 and nlohmann_json 3.12.0 installations, or use the standalone export with both source archives. Desktop builds also need Qt 6.4+; Aria 3.5.0 includes the Qt edit-echo fix. Use `--file trial.json` on both hosts to try it without touching real data.

<a id="guide-quick-start"></a>

## Quick start

Install the build tools and register one workspace shared by your projects:

```bash
python -m pip install -r requirements-build.txt
python -m forgedeps init /path/to/ForgeDepsWorkspace
python scripts/build.py --test
```

Builds use the recorded `dependencies.json` selection without selecting new releases. `FORGEDEPS_HOME` overrides the registered workspace. Sources live in `sources/`; Aria and third-party SDKs live in `build/<name>/<target>/`. Applications link those prefixes directly. Each target keeps one current artifact; changes to versions, compilers, ABI, source contents or recipes rebuild it transactionally and preserve the previous artifact on failure.

`--aria-root /path/to/Aria` (CMake `ARIA_DIR`, or Tutorial `ARIA_ROOT`) selects editable sources which are still content-hashed and built into the shared SDK. Qt, NDK and Apple SDKs are installed separately; actual toolchain and Qt contents participate in artifact identity. Use `scripts/ci/update_dependencies.py` to change versions, then review and commit the lock.

The Python entry holds reader leases through configure, build, tests and deployment. For manual commands use `python -m forgedeps.build_kit.session --configure -- cmake -S ... -B ...`, then `python -m forgedeps.build_kit.session --build-dir <build> -- <command>`. Offline builds require prepared sources/downloads and the toolchain; incompatible or modified artifacts fail verification.

`fetch_aria.py` is optional shared-source preparation. Local mirror development checkouts require `--source <repo> --destination <path>`. Application builds prepare their SDK automatically.

The default builds 19 demos. `--all-demos --test` includes the Qt6 and HTTP demos (21 total). `--aria-prefix <prefix>` consumes an existing SDK at the exact locked version and is mutually exclusive with `--aria-root`.

<a id="guide-chapters"></a>

## Chapters

All articles are available in Chinese and English.

| # | Chapter | demo | Text |
|---|---|------|------|
| 01 | Thin views, strong core: write the rules once | `ch01_bill` | [中文](docs/01-轻界面强内核.md) · [English](docs/01-thin-views-strong-core.en.md) |
| 02 | First reactive program in ten minutes | `ch02_hello` | [中文](docs/02-十分钟跑起第一个响应式程序.md) · [English](docs/02-first-reactive-program-in-ten-minutes.en.md) |
| 03 | Property in depth: reading, tracking, the equality gate | `ch03_property` | [中文](docs/03-Property精讲-读写追踪与等值门.md) · [English](docs/03-property-in-depth.en.md) |
| 04 | The magic of Computed: automatic dependency tracking | `ch04_computed` | [中文](docs/04-Computed的魔法-自动依赖追踪.md) · [English](docs/04-computed-dependency-tracking.en.md) |
| 05 | batch / untracked / Effect: controlling notification scope | `ch05_batch` | [中文](docs/05-batch-untracked-Effect.md) · [English](docs/05-batch-untracked-effect.en.md) |
| 06 | Subscription: expressing lifetime with scope | `ch06_subscription` | [中文](docs/06-Subscription-生命周期与RAII.md) · [English](docs/06-subscription-lifetime-and-raii.en.md) |
| 07 | Two pitfalls: phantom and circular dependencies | `ch07_pitfalls` | [中文](docs/07-幽灵依赖与循环依赖.md) · [English](docs/07-phantom-and-circular-dependencies.en.md) |
| 08 | Command and AsyncCommand: actions have state too | `ch08_command` | [中文](docs/08-Command与AsyncCommand.md) · [English](docs/08-command-and-async-command.en.md) |
| 09 | ObservableList: a list that announces its changes | `ch09_list` | [中文](docs/09-ObservableList.md) · [English](docs/09-observable-list.en.md) |
| 10 | Derived views: filtering, sorting, deduplication, paging | `ch10_derived` | [中文](docs/10-派生视图.md) · [English](docs/10-derived-views.en.md) |
| 11 | reconcile: refreshing a list from fresh data | `ch11_reconcile` | [中文](docs/11-reconcile增量更新.md) · [English](docs/11-reconcile.en.md) |
| 12 | Validator: validation is reactive too | `ch12_validation` | [中文](docs/12-Validator表单校验.md) · [English](docs/12-validator.en.md) |
| 13 | ViewModel lifecycle: activation, parent-child, destroy hooks | `ch13_viewmodel` | [中文](docs/13-ViewModel生命周期.md) · [English](docs/13-viewmodel-lifecycle.en.md) |
| 14 | BindingEngine: wiring Properties to a UI | `ch14_binding` | [中文](docs/14-BindingEngine.md) · [English](docs/14-binding-engine.en.md) |
| 15 | The adapter layer: one ViewModel, five UIs | `ch15_qt6` `ch15_http` | [中文](docs/15-适配器体系.md) · [English](docs/15-adapter-layer.en.md) |
| 16 | Writing your own IViewAdapter | `ch16_adapter` | [中文](docs/16-自己写适配器.md) · [English](docs/16-writing-an-adapter.en.md) |
| 17 | Coroutines, concurrency, and cancellation | `ch17_async` | [中文](docs/17-协程与取消.md) · [English](docs/17-coroutines-and-cancellation.en.md) |
| 18 | Diagnostics: exporting the reactive graph | `ch18_diagnostics` | [中文](docs/18-诊断.md) · [English](docs/18-diagnostics.en.md) |
| 19 | Testing: how to know your reactive code is correct | `ch19_testing` | [中文](docs/19-测试.md) · [English](docs/19-testing.en.md) |
| 20 | Putting it together: a todo list built with Aria | `ch20_ecosystem` | [中文](docs/20-综合实战.md) · [English](docs/20-putting-it-together.en.md) |

## Requirements

| Item | Requirement |
|---|---|
| CMake | >= 3.21 |
| Compiler | MSVC v143+ (VS 2022/2026) / GCC 14+ / Clang 19+ / AppleClang 21+ |
| C++ standard | C++23 baseline (required by the Aria framework) |
| Other dependencies | Default chapters use Aria core, async, runtime and binding; no UI toolkit is required |

> Chapter 15 covers the Qt6 and HTTP adapters. Its two demos are excluded from the default build and require `-DARIA_TUTORIAL_QT6=ON` / `-DARIA_TUTORIAL_HTTP=ON`. The chapter explains this in detail.

### Windows notes

The `.ps1` scripts require a ready compiler environment: open **Developer PowerShell for VS**, or make sure `cmake` and `cl.exe` are on `PATH`.

## Repository layout

```
AriaTutorial/
├── CMakeLists.txt              # top-level build: locate Aria, collect demos
├── demos/
│   ├── CMakeLists.txt          # one target per chapter; ch15's two are gated
│   ├── common/                 # shared helpers (tutorial in-memory adapter)
│   ├── ch01_bill/main.cpp
│   ├── ch02_hello/main.cpp
│   ├── ...                     # ch03 - ch20, 19 default targets, 21 with optional Qt6/HTTP demos
│   ├── ch15_qt6/main.cpp       # needs Qt6
│   ├── ch15_http/main.cpp      # needs Aria's HTTP module
│   └── ch20_ecosystem/main.cpp
├── docs/                       # articles, Chinese and English versions (40 files)
│   ├── 01-轻界面强内核.md
│   ├── 01-thin-views-strong-core.en.md
│   └── ...                     # Chinese docs keep Chinese names; English docs are ASCII + .en.md
├── images/                     # one SVG figure per chapter, one per language
│   ├── ch01-why-aria.zh.svg
│   ├── ch01-why-aria.en.svg
│   └── ...
└── scripts/
    ├── run-all.ps1
    └── run-all.sh
```

## The figures

<img src="images/ch01-why-aria.en.svg" alt="One piece of logic, two ways to wire it: sync code grows with the platform count on the left, Aria splits out one layer on the right" width="100%">

Every chapter opens with one figure that draws the single idea that chapter is about -- a data flow, a dependency graph, a state machine, or a timeline.

The figures follow the same rule as the text: **every number in a figure comes from that chapter's actual demo run**. The recompute counters in chapter 4 (1 to 2 to 3), the edit-operation counts in chapter 11, the measured concurrency time in chapter 17 (62 ms) -- all of them can be reproduced by running `build/bin/chNN_xxx`.

Each figure is an SVG under `images/`, so you can change the wording or the palette; GitHub renders vector figures natively, no PNG export needed.

## How articles and demos stay in sync

Article snippets follow the implementations under `demos/`. Changes to examples require checking the corresponding snippets, output and figures. Current CI builds and runs demos; it does not compare every article and SVG character for character.

Run `ctest --test-dir build --output-on-failure` to check enabled demos, each with a 30-second timeout. Chapter 15 uses `--smoke`: Qt checks labels, buttons and state propagation; HTTP checks startup on a temporary port, state updates and shutdown. These do not replace full GUI or browser interaction tests.

On 2026-09-30, all 21 demo tests passed against Aria `27fda0e03571` on macOS / AppleClang 21, including Qt6 and HTTP. Historical timings in the articles are not expected output on every machine.

## Related repositories

| Repository | Description |
|---|---|
| [Aria](https://github.com/dqsjqian/Aria) | The framework: reactive core, binding layer, five adapters |
| [AriaTools](https://github.com/dqsjqian/AriaTools) | Flagship example: one ViewModel driving Qt / iOS / Android / Web |
| [AriaAgent](https://github.com/dqsjqian/AriaAgent) | Provider-agnostic LLM agent GUI |
| [AriaRead](https://github.com/dqsjqian/AriaRead) | Cross-platform book-source engine with an HTTP-adapter web UI |

## License

[MIT](LICENSE) © 2026 aria contributors

Own code is MIT-licensed; third-party components retain their licenses. See [Third-Party Notices](THIRD_PARTY_NOTICES.md) for distribution requirements.
