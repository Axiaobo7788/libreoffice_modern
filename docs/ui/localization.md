# Localization and identity-neutral source

LibreOffice Modern uses English as the application source language. The first supported UI locales
are English (`en`, source-string fallback with no application translator installed) and Simplified
Chinese (`zh_CN`, `translations/libreoffice_modern_zh_CN.ts`). CMake's Qt Linguist integration
extracts source strings and compiles the catalogue into `:/i18n`; no build-machine translation path
is embedded in the application.

```sh
cmake -S . -B out/migration-verification -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build out/migration-verification --target update_translations -j1
cmake --build out/migration-verification --target release_translations -j1
```

New LibreOffice Modern-owned user-facing QML text uses `qsTr()`; C++ uses `tr()` or
`QCoreApplication::translate()`. Dynamic values use translator-safe placeholders such as `%1`, and
future plurals use Qt's plural API. `LmTheme.tr(english, chinese)` is a legacy compatibility bridge:
its existing calls migrate as related UI is touched, and the source guard rejects any increase.
Machine identifiers such as UNO names, Registry IDs, protocol keys, JSON properties, enum values
and file-format identifiers are never translated.

Official Classic command and menu labels belong to LibreOffice. When reliable localized upstream
metadata is available, those strings retain that provenance instead of being copied into a second
hand-maintained Qt catalogue. Existing bounded Classic translations remain migration debt; this
foundation does not claim complete Classic localization.

`UiLanguageController` installs or removes one embedded translator and asks the existing QML engine
to retranslate. Unsupported or missing catalogues fail safely to English. It does not call
`QLocale::setDefault()` and does not alter Writer document language, selection language or document
content. The old `LmTheme.language` value follows the controller only as a temporary compatibility
bridge for unmigrated components.

Tracked production source, scripts and fixtures are identity-neutral. Developer names, account
owners, emails, hostnames, real user-home paths and personal profiles do not define runtime or
publishing behavior. Tests use synthetic identities. Required third-party authorship, licences,
canonical external links and historical reports keep their provenance. Run
`python3 scripts/agent/check-source-privacy.py` to enforce the high-signal identity checks and the
legacy bilingual-helper ceiling.

## Audit checkpoint

- **PRODUCTION:** no personal identity dependency found after this change.
- **TOOLING:** the evidence publisher's hard-coded repository owner was found and removed. It now
  derives the owner from `origin`, while requiring GitHub, the `libreoffice_modern` repository name,
  the actual repository root, the dedicated `ui-previews` worktree, a clean tree and fast-forward
  history.
- **FIXTURES:** no developer identity found. `Example User`-style identities remain synthetic; the
  `/home/private/...` publisher test is an explicit adversarial sanitization fixture.
- **DOC-ONLY / PROVENANCE:** canonical repository URLs and historical execution records retain their
  factual owner/path where needed.
- **HISTORY-ONLY:** Git author/committer metadata and local Git configuration are outside this source
  migration and were not rewritten.
