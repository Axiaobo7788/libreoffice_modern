# Localization and identity-neutral source

LibreOffice Modern uses **English as its only source language**. Human and translation-platform
edits belong in tracked Qt Linguist catalogues under `translations/*.ts`; the current supported
target locale is Simplified Chinese (`zh_CN`). Generated `.qm` files are build artefacts embedded
under `:/i18n`, not translation source.

The repository is directly usable as a Weblate Qt Linguist component with these facts:

- format: Qt Linguist TS;
- source language: English;
- translation file mask: `translations/libreoffice_modern_*.ts`;
- current target: `translations/libreoffice_modern_zh_CN.ts`;
- runtime output: `.qm` compiled by Qt Linguist.

```sh
cmake -S . -B out/migration-verification -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build out/migration-verification --target update_translations -j1
cmake --build out/migration-verification --target release_translations -j1
```

`update_translations` uses Qt's supported `-no-obsolete` mode so active extraction remains the
catalogue identity and vanished history does not accumulate indefinitely. QML uses `qsTr()` or
`qsTranslate()`; C++ uses `tr()`, `QCoreApplication::translate()` and Qt extraction markers. Dynamic
values use `%1`-style placeholders, and future plurals use Qt's plural API. Inline bilingual helpers,
hard-coded locale dictionaries and target-language UI strings beside English source are forbidden.
Machine identifiers such as UNO names, Registry IDs, protocol keys, JSON properties, enum values,
file-format IDs and `objectName` values are never translated.

`UiLanguageController` is the sole application-UI locale authority. It installs or removes one
embedded translator and asks the existing QML engine to retranslate. English uses source-string
fallback; unsupported or missing catalogues also fail safely to English. Locale switching does not
call `QLocale::setDefault()` and does not alter Writer document language, content, dirty state or
history.

Classic **Tools > Options > Languages and Locales – General** exposes the supported interface
languages through the same controller. Apply and OK save the choice in the application's Qt
settings and apply it immediately. Cancel drops an unapplied choice, and a new process restores
the saved preference before loading QML. This page covers the application interface language.
Writer document language remains available through its separate document controls.

Official Classic commands and menus originate in LibreOffice. The bounded Chinese labels already
used by the product live in the `CommandLabels` and `LibreOfficeClassicMenus` catalogue contexts,
with provenance comments, only to preserve current UX. `QT_TRANSLATE_NOOP` keeps dynamic command
sources discoverable by `lupdate`. This temporary compatibility surface must eventually yield to
reliable upstream LibreOffice localized metadata; it is not permission to recreate the complete
LibreOffice translation catalogue.

Tracked production source, scripts and fixtures remain identity-neutral. Developer names, account
owners, emails, hostnames, real user-home paths and personal profiles do not define runtime or
publishing behavior. Tests use synthetic identities. Required third-party authorship, licences,
canonical external links and historical reports retain their provenance. Run
`python3 scripts/agent/check-source-privacy.py` to enforce both the high-signal identity rules and
the catalogue-ownership boundary. The guard permits controlled multilingual document fixtures; it
does not impose an ASCII-only source policy.

## Audit checkpoint

- **PRODUCTION:** no personal identity dependency or inline bilingual translation API is retained.
- **TOOLING:** repository identity is derived from the validated Git origin while publish guards
  still require the expected project root, repository name, dedicated evidence branch, clean tree
  and fast-forward history.
- **FIXTURES:** identities are synthetic. Multilingual controlled documents remain test content,
  rather than application translations.
- **DOC-ONLY / PROVENANCE:** canonical URLs and historical execution records keep their factual
  owner/path where required.
- **HISTORY-ONLY:** Git author and committer metadata are not rewritten.
