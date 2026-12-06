#pragma once

#include "tests/support/ClassicUiHarness.h"

#include <QAccessible>
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QQuickItem>
#include <QString>
#include <QStringList>
#include <QtTest>
#include <cmath>

namespace lm::test::ui {

// Domain-local official toolbar & Colibre icon provenance checks shared ONLY
// by ClassicShellChromeUiTests, ClassicReviewUiTests, and
// ClassicCharacterStylesUiTests (kept out of generic tests/support/ per M0-T §9).

inline void checkToolbarGroups(const ClassicUiHarness &harness,
                               const QString &name,
                               const QStringList &after) {
  auto *bar = harness.findItem(name);
  QVERIFY(bar && bar->isVisible());
  const auto entries = harness.toolbarEntries(bar);
  int separators = 0;
  for (auto *loader : entries)
    separators += ClassicUiHarness::toolbarEntry(loader).value("separator").toBool();
  QCOMPARE(separators, after.size());
  const auto raw = ClassicUiHarness::scriptVariant(bar->property("modelData")).toList();
  QVariantList expectedCommands, actualCommands;
  for (const auto &value : raw) {
    auto entry = value.toMap();
    if (entry.value("visible").toBool() &&
        !entry.value("separator").toBool()) {
      // registryId and children are presentation-layer wiring added by
      // resolveEntry(). The source identity assertion covers the immutable
      // official metadata/order; concrete registry bindings are exercised
      // through enabled/checked state and the feature workflows below.
      entry.remove("registryId");
      entry.remove("children");
      expectedCommands.append(entry);
    }
  }
  QStringList actualAfter;
  QString previousCommand;
  bool previousSeparator = true;
  auto *commands = harness.commands();
  for (auto *loader : entries) {
    QCOMPARE(loader->property("status").toInt(), 1); // Loader.Ready
    auto *item = loader->property("item").value<QQuickItem *>();
    QVERIFY(item);
    // The production ToolBox overflow path keeps every official entry
    // instantiated, but removes clipped entries from the direct toolbar
    // focus/accessibility surface. They remain available in the overflow
    // menu in the same source order.
    QVERIFY(item->isVisible() || loader->property("clipped").toBool());
    const auto entry = ClassicUiHarness::toolbarEntry(loader);
    if (entry.value("separator").toBool()) {
      QVERIFY(!previousSeparator); // No leading or adjacent separator.
      actualAfter.append(previousCommand);
      QCOMPARE(item->width(), 8.);
      QVERIFY(item->height() > 0);
    } else {
      // A composite toolbar entry may attach a verified runtime submenu to
      // an otherwise unchanged official reference item. Compare the source
      // identity/order without treating that presentation-only child model
      // as a mutation of the generated reference data.
      auto identity = entry;
      const bool composite = !identity.value("children").toList().isEmpty();
      identity.remove("children");
      identity.remove("registryId");
      actualCommands.append(identity);
      previousCommand = entry.value("uno").toString();
      const auto registryId = entry.value("registryId").toString();
      const auto *command = commands->get(registryId.isEmpty()
          ? previousCommand == ".uno:FontHeight" ? "writer.fontSize"
            : previousCommand == ".uno:CharFontName" ? "writer.fontName"
            : previousCommand == ".uno:StyleApply" ? "writer.paragraphStyle" : ""
          : registryId);
      const bool renderedCommandEnabled =
          item->property("commandEnabled").isValid()
              ? item->property("commandEnabled").toBool()
              : item->isEnabled();
      const bool lineSpacingAvailable =
          previousCommand == ".uno:LineSpacing" &&
          (commands->get("writer.lineSpacing1")->enabled ||
           commands->get("writer.lineSpacing15")->enabled ||
           commands->get("writer.lineSpacing2")->enabled);
      QCOMPARE(renderedCommandEnabled, command ? command->enabled
                 : previousCommand == ".uno:LineSpacing"
                   ? lineSpacingAvailable
                 : previousCommand == ".uno:TrackChangesBar"
                   ? true
                 : composite || previousCommand == ".uno:AddDirect"
                   || previousCommand == ".uno:OpenFromWriter");
      QCOMPARE(item->property("checked").toBool(),
               command ? command->checked
               : previousCommand == ".uno:TrackChangesBar"
                 ? harness.findItem("classicChrome")
                       ->property("trackChangesToolbarVisible").toBool()
                 : false);
    }
    previousSeparator = entry.value("separator").toBool();
  }
  QVERIFY(entries.isEmpty() || !previousSeparator);
  QCOMPARE(actualCommands, expectedCommands); // All metadata/order unchanged.
  QCOMPARE(actualAfter, after); // Preserve each real group boundary.
}

inline void checkOfficialToolbarGroups(const ClassicUiHarness &harness) {
  checkToolbarGroups(harness, "classicStandardToolbar",
      {".uno:Save", ".uno:PrintPreview", ".uno:Paste",
       ".uno:FormatPaintbrush", ".uno:Redo", ".uno:ControlCodes",
       ".uno:DrawText", ".uno:CharmapControl", ".uno:InsertReferenceField",
       ".uno:TrackChangesBar"});
  checkToolbarGroups(harness, "classicFormatToolbar",
      {".uno:StyleNewByExample", ".uno:CharFontName", ".uno:FontHeight",
       ".uno:Strikeout", ".uno:SubScript", ".uno:ResetAttributes",
       ".uno:CharBackColor", ".uno:JustifyPara", ".uno:SetOutline",
       ".uno:DecrementIndent", ".uno:ParaspaceDecrease"});
}

inline void checkToolbarIcons(const ClassicUiHarness &harness,
                              const QString &toolbar,
                              const QString &inventory,
                              int expectedRendered,
                              int expectedInventory = -1) {
  auto *bar = harness.findItem(toolbar);
  QVERIFY(bar);
  if (expectedInventory < 0)
    expectedInventory = expectedRendered;
  const auto mode =
      harness.theme()->property("effectiveDark").toBool() ? "dark" : "light";
  QFile sources(QStringLiteral(LM_QML_DIR "/../docs/ui/") + inventory);
  QVERIFY(sources.open(QIODevice::ReadOnly));
  QMap<QString, QString> hashes, identities;
  for (const auto &value : QJsonDocument::fromJson(sources.readAll()).object()
                               .value("icons").toArray()) {
    const auto record = value.toObject();
    if (record.value("mode").toString() == mode) {
      const auto assetPath =
          QStringLiteral(LM_QML_DIR "/../") +
          record.value("asset").toString();
      QFile asset(assetPath);
      QVERIFY2(asset.open(QIODevice::ReadOnly), qPrintable(assetPath));
      const auto hash = QString::fromLatin1(QCryptographicHash::hash(
          asset.readAll(), QCryptographicHash::Sha256).toHex());
      QCOMPARE(hash, record.value("sha256").toString());
      hashes.insert(QFileInfo(assetPath).fileName(), hash);
      identities.insert(record.value("uno").toString(),
                        QFileInfo(assetPath).fileName());
    }
  }
  int count = 0;
  QList<QQuickItem *> icons;
  const auto collect = [&](auto &&self, QQuickItem *item) -> void {
    if (item->objectName() == "buttonIcon" &&
        !item->property("source").toUrl().isEmpty())
      icons.append(item);
    for (auto *child : item->childItems())
      self(self, child);
  };
  // Loader-owned delegates follow visual ancestry, not QObject ownership.
  collect(collect, bar);
  for (auto *icon : icons) {
    ++count;
    QTRY_COMPARE(icon->property("status").toInt(), 1); // Image.Ready
    const auto source = icon->property("source").toUrl();
    QVERIFY(source.path().contains(QString("/colibre/%1/").arg(mode)));
    QFile asset(source.toLocalFile());
    QVERIFY(asset.open(QIODevice::ReadOnly));
    QCOMPARE(QString::fromLatin1(QCryptographicHash::hash(
                 asset.readAll(), QCryptographicHash::Sha256).toHex()),
             hashes.value(QFileInfo(source.toLocalFile()).fileName()));
    QCOMPARE(icon->width(), 16.);
    QCOMPARE(icon->height(), 16.);
    QVERIFY(icon->property("sourceSize").toSize().width() >=
            std::ceil(16 * harness.window()->devicePixelRatio()));
    auto *button = icon->parentItem()->parentItem();
    QVERIFY(button);
    const auto entry =
        ClassicUiHarness::scriptVariant(button->property("entry")).toMap();
    QCOMPARE(QFileInfo(source.toLocalFile()).fileName(),
             identities.value(entry.value("uno").toString()));
    QVERIFY(icon->x() >= 0 && icon->y() >= 0);
    QVERIFY(icon->x() + icon->width() <= icon->parentItem()->width());
    QVERIFY(icon->y() + icon->height() <= icon->parentItem()->height());
    QCOMPARE(icon->opacity(), button->isEnabled() ? 1. : .4);
    auto *accessible = QAccessible::queryAccessibleInterface(button);
    QVERIFY(accessible);
    QVERIFY(!accessible->text(QAccessible::Name).isEmpty());
  }
  QCOMPARE(count, expectedRendered);
  QCOMPARE(hashes.size(), expectedInventory);
}

inline void checkStandardIcons(const ClassicUiHarness &harness) {
  // SpellOnline is an official default-hidden Standard item. Its Colibre
  // asset remains packaged and provenance-checked while the 32 default
  // visible entries keep their unchanged official toolbar sequence.
  checkToolbarIcons(harness, "classicStandardToolbar",
                    "classic-icon-sources.json", 32, 33);
}

inline void checkFormattingIcons(const ClassicUiHarness &harness) {
  // The manifest also owns the official Sidebar-only Grow/Shrink assets;
  // the default Formatting toolbar still renders its original 25 icons.
  checkToolbarIcons(harness, "classicFormatToolbar",
                    "classic-format-icon-sources.json", 25, 27);
  for (const auto &uno : {".uno:StyleApply", ".uno:CharFontName", ".uno:FontHeight"}) {
    auto *field = harness.findItem(QString("classic-reference-") + uno);
    QVERIFY(field && !field->isEnabled());
    const auto entry =
        ClassicUiHarness::scriptVariant(field->property("entry")).toMap();
    QVERIFY(entry.value("registryId").toString().isEmpty());
    QVERIFY(field->property("editable").toBool());
    QVERIFY(field->property("editText").toString().isEmpty());
    QVERIFY(!field->findChild<QQuickItem *>("buttonIcon"));
  }
}

inline void checkChangesIcons(const ClassicUiHarness &harness) {
  checkToolbarIcons(harness, "classicTrackChangesToolbar",
                    "classic-changes-icon-sources.json", 16);
}

} // namespace lm::test::ui
