# Changelog

## 0.3.2 — 2026-12-30

- Build the examples with Aria 3.5.1 and Mira 1.7.0. A matching prebuilt package is downloaded, so the first build no longer compiles the libraries.
- Update OpenSSL to 4.1.1 for the TLS configuration of chapter 15.

## 0.3.1 — 2026-12-17

- Use the refreshed Aria 3.5.0 release in local builds and CI. Chapter 15 now uses the matching Mira 1.6.0 dependency through the Aria HTTP adapter.

## 0.3.0 — 2026-12-17

- Add Character Book, a command-line app and an optional Qt desktop app sharing the same C++ logic and persistent data.
- Introduce shared business rules in chapter 1 and demonstrate the `Feature` lifecycle with an older SDK fallback in chapter 13. Update both languages.
- Use Aria 3.5.0 in the dependency lock and CI, and link each demo through its required component.

## 0.2.2 — 2026-12-15

- Align the English and Chinese walkthroughs with the executable examples for batching, validation, cancellation and application composition (chapters 5, 12, 17 and 20).
- Build the examples against Aria 3.4.2 and Mira 1.5.0.

## 0.2.1 — 2026-11-30

- Build the examples, including the optional HTTP and Qt chapters, against Aria 3.4.1 and Mira 1.4.0. The TLS configuration uses OpenSSL 4.1.0 and ForgeRecipes 0.1.11.

## 0.2.0

- Select the published Aria 3.2.0 and Mira 1.1.1 dependencies.
- Add `--all-demos` to build and test all 21 examples, including Qt6 and HTTP,
  through one entry point. Exercise both optional chapters in Linux CI.

- Add one configure/build/test entry point with explicit platform selection.
- Validate typed CMake definitions, configuration, compilers, source/SDK locations
  and cached build identity before fetching or configuring.
- Apply selected macOS architectures and Visual Studio generator platforms to
  the actual application and test projects.
- Add `--aria-prefix` to consume an installed SDK at the exact locked version,
  without fetching source or silently selecting a different system SDK.
