# Development staging: release clearance remains incomplete

LibreOffice runtime LICENSE/NOTICE/CREDITS are copied unchanged. LibreOffice's
primary license is MPL 2.0; its distribution contains Apache-derived and many
third-party components. Match exact runtime LICENSE, provide corresponding
covered source/modifications and notices before redistribution. Source commit
alone does not fulfill source distribution obligations.
https://www.libreoffice.org/licenses/

Qt modules are available under commercial or open-source terms that vary by
module; identify the exact bundled modules/version/license. For LGPL builds,
provide notices/license text, corresponding Qt source/modifications and a
practical replacement/relink path; do not impose restrictions on that right.
https://doc.qt.io/qt-6/licensing.html
https://doc.qt.io/qt-6/qtmodules.html

The local script records Arch package provenance and copies available package
licenses, but does not claim legal review or complete corresponding sources.
Audit plugin/QML/transitive third-party dependencies including image/font,
fcitx, curl, codecs, ICU and system ABI before release. No source/runtime provenance
must be invented. This host-built package is a relocation experiment, not a
clean CI artifact or broadly portable Linux release.
