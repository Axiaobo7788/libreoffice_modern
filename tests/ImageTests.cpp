#define LOK_USE_UNSTABLE_API
#include "document/DocumentSession.h"
#include "commands/CommandRegistry.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>
#ifdef Q_OS_UNIX
#include <signal.h>
#endif
class ImageTests : public QObject {
  Q_OBJECT
  QTemporaryDir work;
private slots:
  void initTestCase() { QVERIFY(work.isValid()); }
  void embeddedImageApiWorkflow_data() {
    QTest::addColumn<QString>("suffix");
    QTest::addColumn<QByteArray>("encoding");
    QTest::newRow("png") << QStringLiteral(".png") << QByteArrayLiteral("PNG");
    QTest::newRow("jpeg") << QStringLiteral(".JPEG") << QByteArrayLiteral("JPEG");
  }
  void embeddedImageApiWorkflow() {
    QFETCH(QString, suffix);
    QFETCH(QByteArray, encoding);
    QTemporaryDir imageFiles(work.path() + "/image-api-XXXXXX");
    QVERIFY(imageFiles.isValid());
    const auto dir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto fixture = dir.filePath("mixed script formatting.odt");
    const auto source = imageFiles.path() + "/image source 中文.odt";
    QVERIFY(QFile::copy(fixture, source));
    auto config=lm::RuntimeConfig::discover();config.profile=imageFiles.path()+"/image-api-profile";
    lm::DocumentSession owned(config);
    QSignalSpy rejected(&owned,&lm::DocumentSession::imageInsertionRejected);
    QSignalSpy results(&owned,&lm::DocumentSession::commandResult);
    QSignalSpy saved(&owned,&lm::DocumentSession::saved);
    const auto bytes=[](const QString &path) { QFile f(path); if(!f.open(QIODevice::ReadOnly))return QByteArray();return f.readAll(); };
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    const auto imagePath=imageFiles.path()+"/图像 sample"+suffix;
    QImage image(240,120,QImage::Format_ARGB32);image.fill(QColor(220,32,48));
    for(int y=0;y<image.height();++y)for(int x=120;x<image.width();++x)image.setPixelColor(x,y,QColor(32,180,96));
    QVERIFY(image.save(imagePath,encoding.constData()));
    QVERIFY(!owned.insertImage(QUrl::fromLocalFile(imagePath),owned.documentEpoch()));QVERIFY(!owned.dirty());
    owned.open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.imageInsertionAvailable(),20000);
    const auto epoch=owned.documentEpoch();
    const auto receipt=[&](const QString &command,int from) {
      for(int i=from;i<results.size();++i) {
        const auto r=QJsonDocument::fromJson(results[i][0].toByteArray()).object();
        if(r.value("commandName").toString()==command)return true;
      } return false;
    };
    for(const auto &url:QList<QUrl>{{},QUrl("https://example.invalid/image.png"),QUrl::fromLocalFile(imageFiles.path()+"/missing.png"),QUrl::fromLocalFile(imageFiles.path())}) {
      QVERIFY(!owned.insertImage(url,epoch));QVERIFY(!owned.dirty());QCOMPARE(bytes(source),original);
    }
    QVERIFY(!owned.insertImage(QUrl::fromLocalFile(imagePath),epoch-1));QVERIFY(!owned.dirty());
    QFile invalid(imageFiles.path()+"/invalid"+suffix);QVERIFY(invalid.open(QIODevice::WriteOnly));invalid.write("Controlled undecodable image bytes");invalid.close();
    auto n=rejected.size();QVERIFY(owned.insertImage(QUrl::fromLocalFile(invalid.fileName()),epoch));
    QTRY_COMPARE_WITH_TIMEOUT(rejected.size(),n+1,10000);QTRY_VERIFY(!owned.dirty());QVERIFY(owned.ready());QCOMPARE(bytes(source),original);
    const auto wrongExtension = imageFiles.path() + "/mismatched" +
        (encoding == "PNG" ? ".jpg" : ".png");
    QVERIFY(QFile::copy(imagePath, wrongExtension));
    n = rejected.size();
    const auto beforeMismatch = results.size();
    QVERIFY(owned.insertImage(QUrl::fromLocalFile(wrongExtension), epoch));
    QTRY_COMPARE_WITH_TIMEOUT(rejected.size(), n + 1, 10000);
    QTRY_VERIFY(!owned.dirty());
    QVERIFY(!receipt(".uno:InsertGraphic", beforeMismatch));
    if (encoding == "JPEG") {
      const auto largeImagePath = imageFiles.path() + "/over decoded budget.jpg";
      QImage largeImage(4096, 2049, QImage::Format_Grayscale8);
      largeImage.fill(128);
      QVERIFY(largeImage.save(largeImagePath, "JPEG"));
      n = rejected.size();
      const auto beforeLargeImage = results.size();
      QVERIFY(owned.insertImage(QUrl::fromLocalFile(largeImagePath), epoch));
      QTRY_COMPARE_WITH_TIMEOUT(rejected.size(), n + 1, 10000);
      QTRY_VERIFY(!owned.dirty());
      QVERIFY(!receipt(".uno:InsertGraphic", beforeLargeImage));
    }
    QFile oversized(imageFiles.path()+"/oversized"+suffix);QVERIFY(oversized.open(QIODevice::WriteOnly));QVERIFY(oversized.resize(16*1024*1024+1));oversized.close();
    QVERIFY(!owned.insertImage(QUrl::fromLocalFile(oversized.fileName()),epoch));QVERIFY(!owned.dirty());
    owned.command(".uno:SelectAll");QTRY_VERIFY(owned.textSelectionValid() && owned.anchorPosition()!=owned.cursorPosition());
    QVERIFY(!owned.imageInsertionAvailable());QVERIFY(!owned.insertImage(QUrl::fromLocalFile(imagePath),epoch));QVERIFY(!owned.dirty());
    owned.open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.imageInsertionAvailable(),20000);
    int from=results.size();QVERIFY(owned.insertImage(QUrl::fromLocalFile(imagePath),owned.documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:InsertGraphic",from),10000);
    bool inserted=false;for(int i=from;i<results.size();++i) { const auto r=QJsonDocument::fromJson(results[i][0].toByteArray()).object();if(r["commandName"]==QString(".uno:InsertGraphic"))inserted=r["success"]==true; }
    QVERIFY(inserted);QTRY_VERIFY(owned.dirty() && !owned.dirtyStateUnknown());QTRY_VERIFY(!owned.imageInsertionAvailable());
    QVERIFY(!owned.insertImage(QUrl::fromLocalFile(imagePath),owned.documentEpoch())); // Never silently replace the selected graphic.
    QVERIFY(!owned.tableInsertionAvailable() && !owned.insertTable(2,2,owned.documentEpoch()));
    const auto insertedPath=imageFiles.path()+"/image inserted.odt",undoPath=imageFiles.path()+"/image undo.odt",redoPath=imageFiles.path()+"/image redo.odt",reopenedPath=imageFiles.path()+"/image reopened.odt";
    const auto saveTo=[&](const QString &path) { owned.save(QUrl::fromLocalFile(path)); };
    n=saved.size();saveTo(insertedPath);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());QCOMPARE(bytes(source),original);
    from=results.size();owned.command(".uno:Undo");QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Undo",from),10000);
    n=saved.size();saveTo(undoPath);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    from=results.size();owned.command(".uno:Redo");QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Redo",from),10000);
    n=saved.size();saveTo(redoPath);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    owned.close();QTRY_VERIFY(!owned.ready());
    const auto retired=imageFiles.path()+"/retired image"+suffix;QVERIFY(QFile::rename(imagePath,retired));QVERIFY(!QFile::exists(imagePath));
    owned.open(QUrl::fromLocalFile(redoPath));QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);
    n=saved.size();saveTo(reopenedPath);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_image_insertion.py"),fixture,retired,insertedPath,undoPath,redoPath,reopenedPath});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    if (auto evidence = qEnvironmentVariable("LM_IMAGE_EVIDENCE"); !evidence.isEmpty()) {
      if (encoding == "JPEG") evidence += "/jpeg";
      QVERIFY(QDir().mkpath(evidence));for(const auto &path:{source,retired,insertedPath,undoPath,redoPath,reopenedPath})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));
      QFile result(evidence+"/odf-check.json");QVERIFY(result.open(QIODevice::WriteOnly));result.write(oracle.readAllStandardOutput());
    }
    const auto readonly=dir.filePath("readonly mixed script.odt");const auto readonlyBytes=bytes(readonly);QVERIFY(!readonlyBytes.isEmpty());
    owned.open(QUrl::fromLocalFile(readonly),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);QVERIFY(owned.readOnly() && !owned.imageInsertionAvailable());
    from=results.size();QVERIFY(!owned.insertImage(QUrl::fromLocalFile(retired),owned.documentEpoch()));QVERIFY(!owned.dirty());QCOMPARE(results.size(),from);QCOMPARE(bytes(readonly),readonlyBytes);
  }
  void imageReplacementWorkflow_data() {
    QTest::addColumn<QString>("suffix");
    QTest::addColumn<QByteArray>("format");
    QTest::newRow("png") << QStringLiteral(".png") << QByteArrayLiteral("PNG");
    QTest::newRow("jpeg") << QStringLiteral(".jpeg") << QByteArrayLiteral("JPEG");
  }
  void imageReplacementWorkflow() {
    QFETCH(QString, suffix);
    QFETCH(QByteArray, format);
    QTemporaryDir replacementFiles(work.path() + "/image-replacement-XXXXXX");
    QVERIFY(replacementFiles.isValid());
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto source = replacementFiles.path() + "/replacement source 中文.odt";
    const auto originalImage = replacementFiles.path() + "/replacement original.png";
    const auto replacementImage = replacementFiles.path() + "/replacement new" + suffix;
    const auto expectedReplacementImage =
        replacementFiles.path() + "/replacement expected snapshot" + suffix;
    QVERIFY(QFile::copy(fixture, source));
    QImage original(240, 120, QImage::Format_ARGB32);
    original.fill(QColor(220, 32, 48));
    QImage replacement(180, 180, QImage::Format_ARGB32);
    replacement.fill(QColor(32, 96, 220));
    QVERIFY(original.save(originalImage, "PNG"));
    QVERIFY(replacement.save(replacementImage, format.constData()));
    QVERIFY(QFile::copy(replacementImage, expectedReplacementImage));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto sourceBytes = bytes(source);

    auto config = lm::RuntimeConfig::discover();
    config.profile = replacementFiles.path() + "/replacement-profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry registry(&owned);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult);
    QSignalSpy replacements(&owned,
                            &lm::DocumentSession::imageReplacementFinished);
    QSignalSpy saved(&owned, &lm::DocumentSession::saved);
    QSignalSpy pickerRequests(&registry,
                              &lm::CommandRegistry::replaceImageRequested);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()
                .value("commandName") == name)
          return true;
      return false;
    };
    int saveCount = 0;
    const auto save = [&](const QString &path) {
      owned.save(QUrl::fromLocalFile(path));
      ++saveCount;
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveCount, 10000);
      QVERIFY(saved.last()[0].toBool());
      QTRY_VERIFY(!owned.dirty());
    };

    auto *action = registry.get("writer.replaceImage");
    QVERIFY(action && !action->enabled);
    owned.open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.imageInsertionAvailable(),
                             20000);
    auto from = results.size();
    owned.command(".uno:GoToEndOfDoc");
    QTRY_VERIFY(receipt(".uno:GoToEndOfDoc", from));
    from = results.size();
    QVERIFY(owned.insertImage(QUrl::fromLocalFile(originalImage),
                              owned.documentEpoch()));
    QTRY_VERIFY(receipt(".uno:InsertGraphic", from));
    QTRY_VERIFY_WITH_TIMEOUT(owned.imageReplacementAvailable() &&
                                 action->enabled,
                             10000);

    const auto baseline = replacementFiles.path() + "/replacement baseline.odt";
    const auto applied = replacementFiles.path() + "/replacement applied.odt";
    const auto undone = replacementFiles.path() + "/replacement undo.odt";
    const auto redone = replacementFiles.path() + "/replacement redo.odt";
    const auto reopened = replacementFiles.path() + "/replacement reopened.odt";
    save(baseline);
    const auto epoch = owned.documentEpoch();
    const auto generation = owned.graphicSelectionGeneration();

    // Official ChangePicture is the menu identity only. Raw UNO and stale
    // object tokens must not bypass the typed replacement contract.
    owned.command(".uno:ChangePicture");
    QVERIFY(owned.imageReplacementError().contains("validated"));
    QVERIFY(!owned.dirty());
    QVERIFY(!owned.replaceImage(QUrl::fromLocalFile(replacementImage), epoch - 1,
                                generation));
    QVERIFY(!owned.replaceImage(QUrl::fromLocalFile(replacementImage), epoch,
                                generation + 1));
    QVERIFY(!owned.dirty());
    QVERIFY(registry.trigger("writer.replaceImage"));
    QCOMPARE(pickerRequests.size(), 1);
    QVERIFY(!owned.imageReplacementPending());

    const auto mismatchedImage = replacementFiles.path() + "/mismatched" +
        (format == "JPEG" ? ".png" : ".jpg");
    QVERIFY(QFile::copy(replacementImage, mismatchedImage));
    const auto undoBeforeRejection = owned.undoHistory();
    const auto redoBeforeRejection = owned.redoHistory();
    const auto rejectedFrom = replacements.size();
    QVERIFY(owned.replaceImage(QUrl::fromLocalFile(mismatchedImage), epoch,
                               generation));
    QTRY_VERIFY_WITH_TIMEOUT(replacements.size() > rejectedFrom, 10000);
    QVERIFY(!replacements.last()[3].toBool());
    QTRY_VERIFY(!owned.dirty() && !owned.imageReplacementPending());
    QCOMPARE(owned.graphicSelectionGeneration(), generation);
    QCOMPARE(owned.undoHistory(), undoBeforeRejection);
    QCOMPARE(owned.redoHistory(), redoBeforeRejection);

    const auto replacementFrom = replacements.size();
    QVERIFY(owned.replaceImage(QUrl::fromLocalFile(replacementImage), epoch,
                               generation));
    QVERIFY(owned.imageReplacementPending() && owned.dirty() &&
            !action->enabled);
    // The selected source is captured synchronously. Later path changes must
    // not alter what the helper receives.
    QImage changed(32, 32, QImage::Format_ARGB32);
    changed.fill(QColor(40, 210, 90));
    QVERIFY(changed.save(replacementImage, format.constData()));
    QTRY_VERIFY_WITH_TIMEOUT(replacements.size() > replacementFrom &&
                                 replacements.last()[3].toBool(),
                             10000);
    QVERIFY(replacements.last()[4].toString().isEmpty());
    QVERIFY(!owned.imageReplacementPending() && owned.dirty() &&
            !owned.dirtyStateUnknown());
    save(applied);

    // A real selection change invalidates the old graphic generation without
    // changing dirty/history state.
    const auto staleGeneration = owned.graphicSelectionGeneration();
    from = results.size();
    owned.command(".uno:GoToEndOfDoc");
    QTRY_VERIFY(receipt(".uno:GoToEndOfDoc", from));
    QTRY_VERIFY(!owned.imageReplacementAvailable());
    QVERIFY(!owned.replaceImage(QUrl::fromLocalFile(replacementImage),
                                owned.documentEpoch(), staleGeneration));
    QVERIFY(!owned.dirty());

    from = results.size();
    QTRY_VERIFY(registry.get("edit.undo")->enabled);
    QVERIFY(registry.trigger("edit.undo"));
    QTRY_VERIFY(receipt(".uno:Undo", from));
    save(undone);
    from = results.size();
    QTRY_VERIFY(registry.get("edit.redo")->enabled);
    QVERIFY(registry.trigger("edit.redo"));
    QTRY_VERIFY(receipt(".uno:Redo", from));
    save(redone);
    owned.close();
    QTRY_VERIFY(!owned.ready());
    QVERIFY(QFile::remove(replacementImage));
    owned.open(QUrl::fromLocalFile(redone));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    save(reopened);

    QProcess oracle;
    oracle.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_image_replacement.py"),
         originalImage, expectedReplacementImage, applied, baseline, undone,
         redone, reopened});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    QVERIFY(QFile::copy(expectedReplacementImage, replacementImage));
    const auto readonly = replacementFiles.path() + "/replacement readonly.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", baseline, readonly});
    QVERIFY(copy.waitForFinished(10000));
    QVERIFY(copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly);
    owned.open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    QVERIFY(owned.readOnly() && !action->enabled);
    QVERIFY(!owned.replaceImage(QUrl::fromLocalFile(replacementImage),
                                owned.documentEpoch(),
                                owned.graphicSelectionGeneration()));
    QVERIFY(!owned.dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    QCOMPARE(bytes(source), sourceBytes);


    if (const auto evidence = qEnvironmentVariable("LM_IMAGE_EVIDENCE");
        !evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));
      for (const auto &path : {source, originalImage, expectedReplacementImage,
                               baseline, applied, undone, redone, reopened,
                               readonly})
        QVERIFY(QFile::copy(path,
                            evidence + "/" + QFileInfo(path).fileName()));
      QFile report(evidence + "/replacement-workflow.json");
      QVERIFY(report.open(QIODevice::WriteOnly));
      report.write(oracle.readAllStandardOutput());
    }
  }
  void imageWrapNativeGuard() {
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto fixture=dir.filePath("mixed script formatting.odt");
    const auto source=work.path()+"/wrap source 中文.odt",png=work.path()+"/wrap owned.png";
    QVERIFY(QFile::copy(fixture,source));
    QImage image(240,120,QImage::Format_ARGB32);image.fill(QColor(220,32,48));QVERIFY(image.save(png,"PNG"));
    const auto bytes=[](const QString &path){QFile f(path);if(!f.open(QIODevice::ReadOnly))return QByteArray();return f.readAll();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    auto config=lm::RuntimeConfig::discover();config.profile=work.path()+"/wrap-native-profile";
    lm::LibreOfficeEngine native(config,std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native,&lm::LibreOfficeEngine::opened),callbacks(&native,&lm::LibreOfficeEngine::callback),context(&native,&lm::LibreOfficeEngine::textContext),graphics(&native,&lm::LibreOfficeEngine::graphicContext),rejected(&native,&lm::LibreOfficeEngine::imageWrapRejected),wrapResults(&native,&lm::LibreOfficeEngine::imageWrapResult),unchanged(&native,&lm::LibreOfficeEngine::editUnchanged),saved(&native,&lm::LibreOfficeEngine::saved),shutdown(&native,&lm::LibreOfficeEngine::shutdownComplete);
    const auto receipt=[&](const QString &name,int from){for(int i=from;i<callbacks.size();++i)if(callbacks[i][1].toInt()==LOK_CALLBACK_UNO_COMMAND_RESULT && QJsonDocument::fromJson(callbacks[i][2].toByteArray()).object().value("commandName")==name)return true;return false;};
    const auto state=[&](const QString &uno){for(int i=callbacks.size()-1;i>=0;--i){auto c=callbacks[i];if(c[1].toInt()==LOK_CALLBACK_STATE_CHANGED && c[2].toByteArray().startsWith(uno.toUtf8()+"="))return QString::fromUtf8(c[2].toByteArray().mid(uno.size()+1));}return QString();};
    native.open(source,77);QTRY_COMPARE_WITH_TIMEOUT(opened.size(),1,20000);
    auto n=callbacks.size();native.command(".uno:GoToEndOfDoc",{});QTRY_VERIFY(receipt(".uno:GoToEndOfDoc",n));
    QTRY_VERIFY(!context.isEmpty() && QJsonDocument::fromJson(context.last()[1].toByteArray()).object().value("content")==QStringLiteral("Beta 字体测试。") && context.last()[2].toInt()==10);
    native.imageWrap(".uno:WrapOff","999",1,77,900);QTRY_COMPARE(rejected.size(),1);QCOMPARE(unchanged.last()[1].toULongLong(),quint64(900));
    n=callbacks.size();native.insertImage(png,"Beta 字体测试。",10,77,901);QTRY_VERIFY(receipt(".uno:InsertGraphic",n));
    QTRY_VERIFY(!graphics.isEmpty() && !graphics.last()[2].toString().isEmpty());
    const auto id=graphics.last()[2].toString();const auto token=graphics.last()[1].toULongLong();
    QTRY_COMPARE(state(".uno:WrapOff"),QString("enabled"));
    QRect bounds;
    for(int i=callbacks.size()-1;i>=0;--i)if(callbacks[i][1].toInt()==LOK_CALLBACK_GRAPHIC_SELECTION){const auto b=callbacks[i][2].toByteArray();const auto fields=b.left(b.indexOf('{')).split(',');if(fields.size()>=4)bounds=QRect(fields[0].trimmed().toInt(),fields[1].trimmed().toInt(),fields[2].trimmed().toInt(),fields[3].trimmed().toInt());break;}
    QVERIFY(bounds.isValid());
    const auto baseline=work.path()+"/wrap baseline.odt",applied=work.path()+"/wrap applied.odt",readonly=work.path()+"/wrap readonly.odt",readonlyAfter=work.path()+"/wrap readonly after.odt";
    native.save(baseline,910);QTRY_COMPARE(saved.size(),1);QVERIFY(saved.last()[2].toBool());
    auto r=rejected.size();n=callbacks.size();
    for(const auto &request:QList<QPair<QString,quint64>>{{".uno:WrapOff",0},{".uno:WrapOff",token+100},{".uno:WrapThroughTransparency",token}})native.imageWrap(request.first,id,request.second,77,920+request.second);
    native.imageWrap(".uno:WrapOff","not-current",token,77,924);native.imageWrap(".uno:WrapOff",id,token,76,925);
    QTRY_COMPARE(rejected.size(),r+5);QVERIFY(!receipt(".uno:WrapOff",n));
    // Generic UNO dispatch must not bypass the typed snapshot API.
    r=rejected.size();native.command(".uno:WrapOff",{},930);QTRY_COMPARE(rejected.size(),r+1);QVERIFY(!receipt(".uno:WrapOff",n));
    // Refresh by real user mouse selection, not a hidden select-for-command.
    const auto click=[&](QPoint point){native.mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN,point.x(),point.y(),1,1,0);native.mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP,point.x(),point.y(),1,1,0);};
    click(QPoint(1600,1600));QTRY_VERIFY(!graphics.isEmpty() && graphics.last()[2].toString().isEmpty());click(bounds.center());QTRY_VERIFY(!graphics.last()[2].toString().isEmpty());
    for(const auto &uno:QStringList{".uno:WrapOff",".uno:WrapOn",".uno:WrapIdeal",".uno:WrapLeft",".uno:WrapRight",".uno:WrapThrough"}) {
      QTRY_COMPARE(state(uno),QString("enabled"));const auto current=graphics.last();n=callbacks.size();r=rejected.size();const auto resultCount=wrapResults.size();
      native.imageWrap(uno,current[2].toString(),current[1].toULongLong(),77,940);QTRY_VERIFY(receipt(uno,n));QTRY_COMPARE(wrapResults.size(),resultCount+1);QCOMPARE(rejected.size(),r);
      const auto result=wrapResults.last();QCOMPARE(result[1].toULongLong(),quint64(940));QCOMPARE(result[2].toString(),uno);QVERIFY(result[3].toBool());QVERIFY(!result[4].toBool());QVERIFY(result[5].toString().isEmpty());
    }
    native.save(applied,950);QTRY_COMPARE(saved.size(),2);QVERIFY(saved.last()[2].toBool());
    // Bypass GUI availability: queue a selection change then the old token.
    const auto stale=graphics.last();r=rejected.size();n=callbacks.size();
    click(QPoint(1600,1600));native.imageWrap(".uno:WrapOff",stale[2].toString(),stale[1].toULongLong(),77,960);
    QTRY_COMPARE(rejected.size(),r+1);QVERIFY(!receipt(".uno:WrapOff",n));QCOMPARE(unchanged.last()[1].toULongLong(),quint64(960));
    QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",baseline,readonly});QVERIFY(copy.waitForFinished(10000));QVERIFY(copy.exitCode()==0);
    const auto readonlyBytes=bytes(readonly);native.open(readonly,78);QTRY_COMPARE_WITH_TIMEOUT(opened.size(),2,20000);QVERIFY(opened.last()[5].toBool());
    click(bounds.center());QTRY_VERIFY(!graphics.isEmpty() && graphics.last()[0].toULongLong()==78 && !graphics.last()[2].toString().isEmpty());
    // Independently queried ReadOnly must reject every mutating slot before
    // postUnoCommand, without relying on callback availability or clipboard type.
    r=rejected.size();n=callbacks.size();const auto ro=graphics.last();
    for(const auto &uno:QStringList{".uno:WrapOff",".uno:WrapOn",".uno:WrapIdeal",".uno:WrapLeft",".uno:WrapRight",".uno:WrapThrough"})native.imageWrap(uno,ro[2].toString(),ro[1].toULongLong(),78,970);
    QTRY_COMPARE(rejected.size(),r+6);QVERIFY(rejected.last()[2].toString().contains("writable"));
    for(const auto &uno:QStringList{".uno:WrapOff",".uno:WrapOn",".uno:WrapIdeal",".uno:WrapLeft",".uno:WrapRight",".uno:WrapThrough"})QVERIFY(!receipt(uno,n));
    native.save(readonlyAfter,980);QTRY_COMPARE(saved.size(),3);QVERIFY(saved.last()[2].toBool());QCOMPARE(bytes(readonly),readonlyBytes);QCOMPARE(bytes(source),original);
    if(const auto evidence=qEnvironmentVariable("LM_IMAGE_EVIDENCE");!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));for(const auto &p:{source,png,baseline,applied,readonly,readonlyAfter})QVERIFY(QFile::copy(p,evidence+"/"+QFileInfo(p).fileName()));
      QJsonArray audit;for(const auto &c:callbacks)if(c[1].toInt()==LOK_CALLBACK_STATE_CHANGED||c[1].toInt()==LOK_CALLBACK_UNO_COMMAND_RESULT||c[1].toInt()==LOK_CALLBACK_GRAPHIC_SELECTION)audit.append(QJsonObject{{"type",c[1].toInt()},{"payload",QString::fromUtf8(c[2].toByteArray())}});
      QFile f(evidence+"/wrap-native-audit.json");QVERIFY(f.open(QIODevice::WriteOnly));f.write(QJsonDocument(QJsonObject{{"callbacks",audit},{"rejections",rejected.size()},{"sourceUntouched",true},{"readonlyUntouched",true}}).toJson());
    }
    native.shutdown();QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(),1,5000);QVERIFY(shutdown.last()[0].toBool());
  }
  void imageWrapImmediateSave() {
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto source=work.path()+"/immediate source 中文.odt",png=work.path()+"/immediate 图像.png";
    QVERIFY(QFile::copy(fixture,source));QImage image(240,120,QImage::Format_ARGB32);image.fill(QColor(220,32,48));QVERIFY(image.save(png,"PNG"));
    auto config=lm::RuntimeConfig::discover();config.profile=work.path()+"/immediate profile";
    lm::DocumentSession owned(config);lm::CommandRegistry registry(&owned);
    QSignalSpy results(&owned,&lm::DocumentSession::commandResult),saved(&owned,&lm::DocumentSession::saved);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object().value("commandName")==uno)return true;return false;};
    owned.open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.imageInsertionAvailable(),20000);
    auto n=results.size();owned.command(".uno:GoToEndOfDoc");QTRY_VERIFY(receipt(".uno:GoToEndOfDoc",n));QTRY_VERIFY(owned.imageInsertionAvailable() && owned.cursorPosition()==10);
    n=results.size();QVERIFY(owned.insertImage(QUrl::fromLocalFile(png),owned.documentEpoch()));QTRY_VERIFY(receipt(".uno:InsertGraphic",n));QTRY_VERIFY(registry.get("writer.imageWrapBefore")->enabled);
    const auto baseline=work.path()+"/immediate baseline.odt",applied=work.path()+"/immediate applied.odt",undone=work.path()+"/immediate undo.odt",redone=work.path()+"/immediate redo.odt",reopened=work.path()+"/immediate reopened.odt";
    owned.save(QUrl::fromLocalFile(baseline));QTRY_COMPARE(saved.size(),1);QVERIFY(saved.last()[0].toBool() && !owned.dirty());QTRY_VERIFY(registry.get("writer.imageWrapBefore")->enabled);
    n=results.size();QVERIFY(registry.trigger("writer.imageWrapBefore"));QVERIFY(owned.dirty());
    // Save is queued before any acknowledgement is processed. The helper must
    // save the applied wrap, and cannot turn an unconfirmed edit into clean data.
    owned.save(QUrl::fromLocalFile(applied));QVERIFY(owned.savePending() && owned.dirty());
    QTRY_VERIFY(receipt(".uno:WrapLeft",n));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),2,10000);QVERIFY(saved.last()[0].toBool());QTRY_VERIFY(!owned.dirty() && !owned.dirtyStateUnknown());
    n=results.size();QTRY_VERIFY(registry.get("edit.undo")->enabled);QVERIFY(registry.trigger("edit.undo"));QTRY_VERIFY(receipt(".uno:Undo",n));
    owned.save(QUrl::fromLocalFile(undone));QTRY_COMPARE(saved.size(),3);QVERIFY(saved.last()[0].toBool());
    n=results.size();QTRY_VERIFY(registry.get("edit.redo")->enabled);QVERIFY(registry.trigger("edit.redo"));QTRY_VERIFY(receipt(".uno:Redo",n));
    owned.save(QUrl::fromLocalFile(redone));QTRY_COMPARE(saved.size(),4);QVERIFY(saved.last()[0].toBool());
    owned.close();QTRY_VERIFY(!owned.ready());owned.open(QUrl::fromLocalFile(redone));QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);
    owned.save(QUrl::fromLocalFile(reopened));QTRY_COMPARE(saved.size(),5);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_image_wrap.py"),"before",fixture,png,baseline,applied,undone,redone,reopened});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    if(const auto evidence=qEnvironmentVariable("LM_IMAGE_EVIDENCE");!evidence.isEmpty()){
      QVERIFY(QDir().mkpath(evidence));for(const auto &path:{source,png,baseline,applied,undone,redone,reopened})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));
      QFile report(evidence+"/wrap-immediate-odf.json");QVERIFY(report.open(QIODevice::WriteOnly));report.write(oracle.readAllStandardOutput());
    }
  }
  void imageWrapWorkflow_data() {
    QTest::addColumn<QString>("mode");QTest::addColumn<QString>("uno");QTest::addColumn<QString>("id");
    QTest::newRow("none")<<"none"<<".uno:WrapOff"<<"writer.imageWrapNone";
    QTest::newRow("parallel")<<"parallel"<<".uno:WrapOn"<<"writer.imageWrapParallel";
    QTest::newRow("optimal")<<"optimal"<<".uno:WrapIdeal"<<"writer.imageWrapOptimal";
    QTest::newRow("before")<<"before"<<".uno:WrapLeft"<<"writer.imageWrapBefore";
    QTest::newRow("after")<<"after"<<".uno:WrapRight"<<"writer.imageWrapAfter";
    QTest::newRow("through")<<"through"<<".uno:WrapThrough"<<"writer.imageWrapThrough";
  }
  void imageWrapWorkflow() {
    QFETCH(QString,mode);QFETCH(QString,uno);QFETCH(QString,id);
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto fixture=dir.filePath("mixed script formatting.odt"),prefix=work.path()+"/"+mode;
    const auto source=prefix+" source 中文.odt",png=prefix+" 图像.png";
    QVERIFY(QFile::copy(fixture,source));QImage image(240,120,QImage::Format_ARGB32);image.fill(QColor(220,32,48));
    for(int y=0;y<120;++y)for(int x=120;x<240;++x)image.setPixelColor(x,y,QColor(32,180,96));QVERIFY(image.save(png,"PNG"));
    const auto bytes=[](const QString &path){QFile f(path);if(!f.open(QIODevice::ReadOnly))return QByteArray();return f.readAll();};
    const auto original=bytes(source);auto config=lm::RuntimeConfig::discover();config.profile=prefix+" profile";
    lm::DocumentSession owned(config);lm::CommandRegistry registry(&owned);
    QSignalSpy results(&owned,&lm::DocumentSession::commandResult),saved(&owned,&lm::DocumentSession::saved),rejected(&owned,&lm::DocumentSession::imageWrapRejected),finished(&owned,&lm::DocumentSession::imageWrapFinished),triggered(&registry,&lm::CommandRegistry::triggered);
    auto *action=registry.get(id);QVERIFY(action && !action->enabled && !action->checkable);
    QVERIFY(!owned.imageWrap(uno,owned.documentEpoch()));QVERIFY(!owned.dirty());
    const auto receipt=[&](const QString &name,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object().value("commandName")==name)return true;return false;};
    owned.open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.imageInsertionAvailable(),20000);
    auto n=results.size();owned.command(".uno:GoToEndOfDoc");QTRY_VERIFY(receipt(".uno:GoToEndOfDoc",n));QTRY_VERIFY(owned.imageInsertionAvailable() && owned.surroundingText()==QStringLiteral("Beta 字体测试。") && owned.cursorPosition()==10);
    n=results.size();QVERIFY(owned.insertImage(QUrl::fromLocalFile(png),owned.documentEpoch()));QTRY_VERIFY(receipt(".uno:InsertGraphic",n));
    QTRY_VERIFY(owned.imageWrapAvailable(uno) && action->enabled && action->stateObserved);QVERIFY(!action->checked);
    const auto baseline=prefix+" baseline.odt",applied=prefix+" applied.odt",undone=prefix+" undo.odt",redone=prefix+" redo.odt",reopened=prefix+" reopened.odt";
    const auto save=[&](const QString &path){owned.save(QUrl::fromLocalFile(path));};
    save(baseline);QTRY_COMPARE(saved.size(),1);QVERIFY(saved.last()[0].toBool() && !owned.dirty());QTRY_VERIFY(action->enabled);
    QVERIFY(!owned.imageWrap(uno,owned.documentEpoch()-1));QVERIFY(!owned.dirty());
    owned.command(uno,"{}");QVERIFY(!owned.dirty());QVERIFY(owned.error().contains("arguments"));QCOMPARE(owned.errorSeverity(),QString("error"));
    n=results.size();QVERIFY(registry.trigger(id));QCOMPARE(triggered.last()[0].toString(),id);
    // Frontend permits one request only; no optimistic checked value.
    QVERIFY(!owned.imageWrap(uno,owned.documentEpoch()));QVERIFY(!action->enabled && !action->checked);
    QTRY_VERIFY(receipt(uno,n));QTRY_COMPARE(finished.size(),1);QVERIFY(finished.last()[2].toBool());QVERIFY(!finished.last()[3].toBool());QVERIFY(finished.last()[4].toString().isEmpty());
    QTRY_VERIFY(owned.dirty() && !owned.dirtyStateUnknown());QVERIFY(owned.error().isEmpty());
    save(applied);QTRY_COMPARE(saved.size(),2);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    // Reapplying the already-current mode is a confirmed native no-op: it
    // must not create history, dirty the document, or show a false warning.
    const auto unchangedCount=finished.size();n=results.size();QVERIFY(registry.trigger(id));QTRY_VERIFY(receipt(uno,n));QTRY_COMPARE(finished.size(),unchangedCount+1);
    QVERIFY(!finished.last()[2].toBool());QVERIFY(finished.last()[3].toBool());QVERIFY(finished.last()[4].toString().isEmpty());QVERIFY(!owned.dirty());QVERIFY(owned.error().isEmpty());
    n=results.size();owned.command(".uno:Undo");QTRY_VERIFY(receipt(".uno:Undo",n));save(undone);QTRY_COMPARE(saved.size(),3);QVERIFY(saved.last()[0].toBool());
    n=results.size();owned.command(".uno:Redo");QTRY_VERIFY(receipt(".uno:Redo",n));save(redone);QTRY_COMPARE(saved.size(),4);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    owned.close();QTRY_VERIFY(!owned.ready());QVERIFY(!action->enabled);
    owned.open(QUrl::fromLocalFile(redone));QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);save(reopened);QTRY_COMPARE(saved.size(),5);QVERIFY(saved.last()[0].toBool());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_image_wrap.py"),mode,source,png,baseline,applied,undone,redone,reopened});QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",baseline,readonly});QVERIFY(copy.waitForFinished(10000));QVERIFY(copy.exitCode()==0);const auto roBytes=bytes(readonly);
    owned.open(QUrl::fromLocalFile(readonly),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);QVERIFY(owned.readOnly() && !action->enabled);n=results.size();QVERIFY(!owned.imageWrap(uno,owned.documentEpoch()));QVERIFY(!registry.trigger(id));QVERIFY(!owned.dirty());QCOMPARE(results.size(),n);QCOMPARE(bytes(readonly),roBytes);QCOMPARE(bytes(source),original);
    if(const auto evidence=qEnvironmentVariable("LM_IMAGE_EVIDENCE");!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));for(const auto &p:{source,png,baseline,applied,undone,redone,reopened,readonly})QVERIFY(QFile::copy(p,evidence+"/"+QFileInfo(p).fileName()));
      QFile f(evidence+"/wrap-"+mode+"-odf.json");QVERIFY(f.open(QIODevice::WriteOnly));f.write(oracle.readAllStandardOutput());
    }
  }
  void imageResizeWorkflow() {
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto prefix = work.path() + "/resize";
    const auto source = prefix + " source 中文.odt";
    const auto png = prefix + " image.png";
    QVERIFY(QFile::copy(fixture, source));
    QImage image(240, 120, QImage::Format_ARGB32);
    image.fill(QColor(42, 94, 210));
    for (int y = 16; y < 104; ++y)
      for (int x = 120; x < 224; ++x)
        image.setPixelColor(x, y, QColor(242, 172, 36));
    QVERIFY(image.save(png, "PNG"));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);

    auto config = lm::RuntimeConfig::discover();
    config.profile = prefix + " profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry registry(&owned);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult);
    QSignalSpy saved(&owned, &lm::DocumentSession::saved);
    QSignalSpy resized(&owned, &lm::DocumentSession::imageResizeFinished);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()
                .value("commandName") == name)
          return true;
      return false;
    };
    int saveCount = 0;
    const auto save = [&](const QString &path) {
      owned.save(QUrl::fromLocalFile(path));
      ++saveCount;
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveCount, 10000);
      QVERIFY(saved.last()[0].toBool());
      QTRY_VERIFY(!owned.dirty());
    };

    owned.open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.imageInsertionAvailable(),
                             20000);
    auto n = results.size();
    owned.command(".uno:GoToEndOfDoc");
    QTRY_VERIFY(receipt(".uno:GoToEndOfDoc", n));
    n = results.size();
    QVERIFY(owned.insertImage(QUrl::fromLocalFile(png),
                              owned.documentEpoch()));
    QTRY_VERIFY(receipt(".uno:InsertGraphic", n));
    QTRY_VERIFY_WITH_TIMEOUT(owned.imageResizeAvailable(), 10000);
    QCOMPARE(owned.graphicSelectionHandles().size(), 8);
    const auto baselineBounds = owned.graphicSelectionBounds();
    QVERIFY(baselineBounds.isValid());

    const auto baseline = prefix + " baseline.odt";
    const auto applied = prefix + " applied.odt";
    const auto undone = prefix + " undo.odt";
    const auto redone = prefix + " redo.odt";
    const auto reopened = prefix + " reopened.odt";
    save(baseline);

    const auto epoch = owned.documentEpoch();
    const auto generation = owned.graphicSelectionGeneration();
    const auto id = owned.graphicSelectionId();
    const auto start = owned.graphicSelectionHandles().at(7).toPoint();
    const auto end = start - QPoint(720, 360);
    QVERIFY(!id.isEmpty());
    const auto rejectedFrom = resized.size();
    QVERIFY(!owned.resizeImage(8, start, end, epoch - 1, generation, id));
    QVERIFY(!owned.resizeImage(8, start, end, epoch, generation + 1, id));
    QVERIFY(!owned.resizeImage(8, start, end, epoch, generation,
                               QStringLiteral("not-current")));
    QVERIFY(!owned.resizeImage(8, start + QPoint(1, 0), end, epoch,
                               generation, id));
    QVERIFY(!owned.resizeImage(8, start, start, epoch, generation, id));
    QCOMPARE(resized.size(), rejectedFrom + 5);
    QVERIFY(!owned.dirty());

    const auto resizeFrom = resized.size();
    QVERIFY(owned.resizeImage(8, start, end, epoch, generation, id));
    QVERIFY(owned.imageResizePending() && owned.dirty());
    const auto commandFrom = results.size();
    owned.command(".uno:Bold");
    QCOMPARE(results.size(), commandFrom);
    QVERIFY(owned.imageResizeError().contains("finish"));
    QTRY_COMPARE_WITH_TIMEOUT(resized.size(), resizeFrom + 1, 10000);
    QVERIFY2(resized.last()[4].toBool(),
             qPrintable(resized.last()[5].toString()));
    QVERIFY(resized.last()[5].toString().isEmpty());
    const auto appliedBounds = resized.last()[3].toRectF();
    QVERIFY(appliedBounds.isValid());
    QVERIFY(appliedBounds.width() < baselineBounds.width());
    QVERIFY(appliedBounds.height() < baselineBounds.height());
    QVERIFY(!owned.imageResizePending() && owned.dirty() &&
            !owned.dirtyStateUnknown());
    save(applied);

    n = results.size();
    QTRY_VERIFY(registry.get("edit.undo")->enabled);
    QVERIFY(registry.trigger("edit.undo"));
    QTRY_VERIFY(receipt(".uno:Undo", n));
    save(undone);
    n = results.size();
    QTRY_VERIFY(registry.get("edit.redo")->enabled);
    QVERIFY(registry.trigger("edit.redo"));
    QTRY_VERIFY(receipt(".uno:Redo", n));
    save(redone);
    owned.close();
    QTRY_VERIFY(!owned.ready());
    owned.open(QUrl::fromLocalFile(redone));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    save(reopened);

    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_image_resize.py"),
                  baseline, applied, undone, redone, reopened});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    const auto readonly = prefix + " readonly.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", baseline, readonly});
    QVERIFY(copy.waitForFinished(10000));
    QVERIFY(copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly);
    owned.open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.readOnly(), 20000);
    owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN,
                baselineBounds.center().toPoint(), 1, 1, 0);
    owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP,
                baselineBounds.center().toPoint(), 1, 1, 0);
    QTRY_VERIFY_WITH_TIMEOUT(!owned.graphicSelectionId().isEmpty() &&
                                 owned.graphicSelectionHandles().size() == 8,
                             10000);
    QVERIFY(!owned.imageResizeAvailable());
    const auto readOnlyHandle =
        owned.graphicSelectionHandles().at(7).toPoint();
    QVERIFY(!owned.resizeImage(8, readOnlyHandle,
                               readOnlyHandle - QPoint(720, 360),
                               owned.documentEpoch(),
                               owned.graphicSelectionGeneration(),
                               owned.graphicSelectionId()));
    QVERIFY(!owned.dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    QCOMPARE(bytes(source), original);


    if (const auto evidence = qEnvironmentVariable("LM_IMAGE_EVIDENCE");
        !evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));
      for (const auto &path : {source, png, baseline, applied, undone, redone,
                               reopened, readonly})
        QVERIFY(QFile::copy(path,
                            evidence + "/" + QFileInfo(path).fileName()));
      QFile report(evidence + "/resize-odf.json");
      QVERIFY(report.open(QIODevice::WriteOnly));
      report.write(oracle.readAllStandardOutput());
    }
  }
  void imageAnchorWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<QString>("uno");
    QTest::addColumn<QString>("id");
    QTest::newRow("paragraph") << "paragraph" << ".uno:SetAnchorToPara"
                                << "writer.imageAnchorParagraph";
    QTest::newRow("character") << "character" << ".uno:SetAnchorAtChar"
                                << "writer.imageAnchorCharacter";
    QTest::newRow("as-character") << "as-character"
                                   << ".uno:SetAnchorToChar"
                                   << "writer.imageAnchorAsCharacter";
  }
  void imageAnchorWorkflow() {
    QFETCH(QString, mode);
    QFETCH(QString, uno);
    QFETCH(QString, id);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto prefix = work.path() + "/anchor " + mode;
    const auto source = prefix + " source 中文.odt";
    const auto png = prefix + " image.png";
    QVERIFY(QFile::copy(fixture, source));
    QImage image(240, 120, QImage::Format_ARGB32);
    image.fill(QColor(62, 92, 212));
    for (int y = 20; y < 100; ++y)
      for (int x = 120; x < 220; ++x)
        image.setPixelColor(x, y, QColor(242, 174, 38));
    QVERIFY(image.save(png, "PNG"));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      if (!file.open(QIODevice::ReadOnly))
        return QByteArray();
      return file.readAll();
    };
    const auto original = bytes(source);
    auto config = lm::RuntimeConfig::discover();
    config.profile = prefix + " profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry registry(&owned);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult);
    QSignalSpy saved(&owned, &lm::DocumentSession::saved);
    QSignalSpy anchors(&owned, &lm::DocumentSession::imageAnchorFinished);
    QSignalSpy triggered(&registry, &lm::CommandRegistry::triggered);
    auto *action = registry.get(id);
    QVERIFY(action && !action->enabled && !action->checkable &&
            !action->stateObserved);
    QVERIFY(!owned.imageAnchor(uno, owned.documentEpoch(), 0));
    QVERIFY(!owned.dirty());
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()
                .value("commandName") == name)
          return true;
      return false;
    };
    owned.open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.imageInsertionAvailable(),
                             20000);
    auto n = results.size();
    owned.command(".uno:GoToEndOfDoc");
    QTRY_VERIFY(receipt(".uno:GoToEndOfDoc", n));
    n = results.size();
    QVERIFY(owned.insertImage(QUrl::fromLocalFile(png),
                              owned.documentEpoch()));
    QTRY_VERIFY(receipt(".uno:InsertGraphic", n));
    QTRY_VERIFY_WITH_TIMEOUT(owned.imageAnchorAvailable(uno) &&
                                 action->enabled,
                             10000);
    QVERIFY(!action->checkable && !action->checked &&
            !action->stateObserved);
    // InsertGraphic defaults to To Character. Give that row a verified
    // paragraph baseline so every target below must create one history entry.
    if (mode == "character") {
      auto *paragraph = registry.get("writer.imageAnchorParagraph");
      QTRY_VERIFY(paragraph && paragraph->enabled);
      const auto from = anchors.size();
      QVERIFY(registry.trigger(paragraph->id));
      QTRY_COMPARE_WITH_TIMEOUT(anchors.size(), from + 1, 10000);
      QVERIFY(anchors.last()[4].toBool());
    }
    const auto baseline = prefix + " baseline.odt";
    const auto applied = prefix + " applied.odt";
    const auto undone = prefix + " undo.odt";
    const auto redone = prefix + " redo.odt";
    const auto reopened = prefix + " reopened.odt";
    auto saveCount = 0;
    const auto save = [&](const QString &path) {
      owned.save(QUrl::fromLocalFile(path));
      ++saveCount;
      const auto expectedSaveCount = saveCount;
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), expectedSaveCount, 10000);
      QVERIFY(saved.last()[0].toBool());
      QTRY_VERIFY(!owned.dirty());
    };
    save(baseline);
    QTRY_VERIFY_WITH_TIMEOUT(action->enabled, 10000);
    const auto epoch = owned.documentEpoch();
    const auto generation = owned.graphicSelectionGeneration();
    QVERIFY(!owned.imageAnchor(uno, epoch - 1, generation));
    QVERIFY(!owned.imageAnchor(uno, epoch, generation + 1));
    QVERIFY(!owned.dirty());
    owned.command(uno);
    QVERIFY(!owned.dirty());
    QVERIFY(owned.imageAnchorError().contains("validated"));
    const auto anchorFrom = anchors.size();
    QVERIFY(registry.trigger(id));
    QCOMPARE(triggered.last()[0].toString(), id);
    QVERIFY(owned.imageAnchorPending() && owned.dirty());
    QVERIFY(!action->enabled);
    QVERIFY(!owned.imageAnchor(uno, epoch,
                               owned.graphicSelectionGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(anchors.size(), anchorFrom + 2, 10000);
    QVERIFY(anchors.last()[4].toBool());
    QVERIFY(anchors.last()[5].toString().isEmpty());
    QVERIFY(!owned.imageAnchorPending() && owned.dirty() &&
            !owned.dirtyStateUnknown());
    save(applied);

    // Reapplying the current action is a verified no-op: it must not leave a
    // false dirty state or claim a successful mutation.
    QTRY_VERIFY_WITH_TIMEOUT(action->enabled, 10000);
    auto from = anchors.size();
    QVERIFY(registry.trigger(id));
    QTRY_COMPARE_WITH_TIMEOUT(anchors.size(), from + 1, 10000);
    QVERIFY(!anchors.last()[4].toBool());
    QVERIFY(anchors.last()[5].toString().contains("already present"));
    QTRY_VERIFY(!owned.dirty());

    n = results.size();
    QTRY_VERIFY(registry.get("edit.undo")->enabled);
    QVERIFY(registry.trigger("edit.undo"));
    QTRY_VERIFY(receipt(".uno:Undo", n));
    save(undone);
    n = results.size();
    QTRY_VERIFY(registry.get("edit.redo")->enabled);
    QVERIFY(registry.trigger("edit.redo"));
    QTRY_VERIFY(receipt(".uno:Redo", n));
    save(redone);
    owned.close();
    QTRY_VERIFY(!owned.ready());
    QVERIFY(!action->enabled);
    owned.open(QUrl::fromLocalFile(redone));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    save(reopened);

    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_image_anchor.py"),
                  mode, baseline, applied, undone, redone, reopened});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    const auto readonly = prefix + " readonly.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", baseline, readonly});
    QVERIFY(copy.waitForFinished(10000));
    QVERIFY(copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly);
    owned.open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    QVERIFY(owned.readOnly() && !action->enabled);
    QVERIFY(!owned.imageAnchor(uno, owned.documentEpoch(),
                               owned.graphicSelectionGeneration()));
    QVERIFY(!registry.trigger(id));
    QVERIFY(!owned.dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    QCOMPARE(bytes(source), original);

    // A real selection change invalidates the captured graphic generation.
    owned.open(QUrl::fromLocalFile(source), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.imageInsertionAvailable(),
                             20000);
    n = results.size();
    owned.command(".uno:GoToEndOfDoc");
    QTRY_VERIFY(receipt(".uno:GoToEndOfDoc", n));
    n = results.size();
    QVERIFY(owned.insertImage(QUrl::fromLocalFile(png),
                              owned.documentEpoch()));
    QTRY_VERIFY(receipt(".uno:InsertGraphic", n));
    QTRY_VERIFY(owned.imageAnchorAvailable(uno));
    save(prefix + " selection baseline.odt");
    const auto staleGeneration = owned.graphicSelectionGeneration();
    n = results.size();
    owned.command(".uno:GoToEndOfDoc");
    QTRY_VERIFY(receipt(".uno:GoToEndOfDoc", n));
    QTRY_VERIFY(!owned.imageAnchorAvailable(uno));
    QVERIFY(!owned.imageAnchor(uno, owned.documentEpoch(), staleGeneration));
    QVERIFY(!owned.dirty());

    if (const auto evidence = qEnvironmentVariable("LM_IMAGE_EVIDENCE");
        !evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));
      for (const auto &path : {source, png, baseline, applied, undone, redone,
                               reopened, readonly})
        QVERIFY(QFile::copy(path,
                            evidence + "/" + QFileInfo(path).fileName()));
      QFile report(evidence + "/anchor-" + mode + "-odf.json");
      QVERIFY(report.open(QIODevice::WriteOnly));
      report.write(oracle.readAllStandardOutput());
    }
  }
  void imageArrangeNativeGuard() {
    const auto dir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto sourceFixture = dir.filePath(QStringLiteral("image arrange.odt"));
    const auto readonlyFixture =
        dir.filePath(QStringLiteral("readonly image arrange.odt"));
    const auto source = work.path() + "/arrange source 中文.odt";
    const auto readonly = work.path() + "/arrange readonly 中文.odt";
    QVERIFY(QFile::copy(sourceFixture, source));
    QVERIFY(QFile::copy(readonlyFixture, readonly));
    const auto bytes = [](const QString &path) {
      QFile f(path);
      return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    const auto originalSource = bytes(source);
    const auto originalReadonly = bytes(readonly);
    QVERIFY(!originalSource.isEmpty() && !originalReadonly.isEmpty());

    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/arrange-native-profile";
    lm::LibreOfficeEngine native(
        config, std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened);
    QSignalSpy callbacks(&native, &lm::LibreOfficeEngine::callback);
    QSignalSpy graphics(&native, &lm::LibreOfficeEngine::graphicContext);
    QSignalSpy arrangeResults(&native,
                              &lm::LibreOfficeEngine::imageArrangeResult);
    QSignalSpy unchanged(&native, &lm::LibreOfficeEngine::editUnchanged);
    QSignalSpy saved(&native, &lm::LibreOfficeEngine::saved);
    QSignalSpy shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < callbacks.size(); ++i)
        if (callbacks[i][1].toInt() == LOK_CALLBACK_UNO_COMMAND_RESULT &&
            QJsonDocument::fromJson(callbacks[i][2].toByteArray())
                    .object()
                    .value("commandName") == name)
          return true;
      return false;
    };
    const auto state = [&](const QString &uno) {
      for (int i = callbacks.size() - 1; i >= 0; --i) {
        const auto c = callbacks[i];
        if (c[1].toInt() == LOK_CALLBACK_STATE_CHANGED &&
            c[2].toByteArray().startsWith(uno.toUtf8() + "="))
          return QString::fromUtf8(c[2].toByteArray().mid(uno.size() + 1));
      }
      return QString();
    };
    const auto click = [&](QPoint point) {
      native.mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, point.x(), point.y(), 1, 1,
                   0);
      native.mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, point.x(), point.y(), 1, 1, 0);
    };

    native.open(source, 77);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000);
    QVERIFY(!opened.last()[5].toBool());

    // Rejected before any graphic is selected.
    native.imageArrange(QStringLiteral(".uno:BringToFront"),
                        QStringLiteral("999"), 1, 77, 900);
    QTRY_COMPARE(arrangeResults.size(), 1);
    QVERIFY(!arrangeResults.last()[5].toBool() &&
            !arrangeResults.last()[6].toBool());
    QCOMPARE(unchanged.last()[1].toULongLong(), quint64(900));

    // Select ImageA (left strip).
    click(QPoint(2200, 3100));
    QTRY_VERIFY_WITH_TIMEOUT(
        !graphics.isEmpty() && !graphics.last()[2].toString().isEmpty(), 10000);
    const auto id = graphics.last()[2].toString();
    const auto token = graphics.last()[1].toULongLong();
    QTRY_COMPARE(state(QStringLiteral(".uno:BringToFront")),
                 QStringLiteral("enabled"));

    auto r = arrangeResults.size();
    auto n = callbacks.size();
    native.imageArrange(QStringLiteral(".uno:BringToFront"), id, 0, 77, 920);
    native.imageArrange(QStringLiteral(".uno:BringToFront"), id, token + 100, 77,
                        921);
    native.imageArrange(QStringLiteral(".uno:SetObjectToForeground"), id, token,
                        77, 922);
    native.imageArrange(QStringLiteral(".uno:BringToFront"),
                        QStringLiteral("not-current"), token, 77, 923);
    native.imageArrange(QStringLiteral(".uno:BringToFront"), id, token, 76, 924);
    QTRY_COMPARE(arrangeResults.size(), r + 5);
    QVERIFY(!receipt(QStringLiteral(".uno:BringToFront"), n));
    QVERIFY(!receipt(QStringLiteral(".uno:SetObjectToForeground"), n));

    // Raw UNO dispatch must not bypass the typed API.
    r = arrangeResults.size();
    native.command(QStringLiteral(".uno:BringToFront"), {}, 930);
    QTRY_COMPARE(arrangeResults.size(), r + 1);
    QVERIFY(!arrangeResults.last()[5].toBool() &&
            !arrangeResults.last()[6].toBool());
    QVERIFY(arrangeResults.last()[7].toString().contains(
        QStringLiteral("validated")));
    QVERIFY(!receipt(QStringLiteral(".uno:BringToFront"), n));

    // Exercise all 4 Arrange commands on ImageA (BringToFront -> SendToBack ->
    // ObjectForwardOne -> ObjectBackOne) so every slot produces a real undoable
    // mutation despite SfxVoidItem returning success=false.
    for (const auto &uno : {QStringLiteral(".uno:BringToFront"),
                            QStringLiteral(".uno:SendToBack"),
                            QStringLiteral(".uno:ObjectForwardOne"),
                            QStringLiteral(".uno:ObjectBackOne")}) {
      QTRY_COMPARE(state(uno), QStringLiteral("enabled"));
      const auto current = graphics.last();
      n = callbacks.size();
      r = arrangeResults.size();
      native.imageArrange(uno, current[2].toString(),
                          current[1].toULongLong(), 77, 940);
      QTRY_VERIFY(receipt(uno, n));
      QTRY_COMPARE(arrangeResults.size(), r + 1);
      const auto res = arrangeResults.last();
      QCOMPARE(res[1].toULongLong(), quint64(940));
      QCOMPARE(res[4].toString(), uno);
      QVERIFY(res[5].toBool());
      QVERIFY(!res[6].toBool());
      QVERIFY(res[7].toString().isEmpty());
    }

    // Deselect to text cursor: stale token rejected without UNO_COMMAND_RESULT.
    const auto stale = graphics.last();
    click(QPoint(1600, 1450));
    QTRY_VERIFY_WITH_TIMEOUT(
        !graphics.isEmpty() && graphics.last()[2].toString().isEmpty(), 10000);
    QTRY_COMPARE(state(QStringLiteral(".uno:BringToFront")),
                 QStringLiteral("disabled"));
    r = arrangeResults.size();
    n = callbacks.size();
    native.imageArrange(QStringLiteral(".uno:BringToFront"), stale[2].toString(),
                        stale[1].toULongLong(), 77, 960);
    QTRY_COMPARE(arrangeResults.size(), r + 1);
    QVERIFY(!arrangeResults.last()[5].toBool() &&
            !arrangeResults.last()[6].toBool());
    QVERIFY(!receipt(QStringLiteral(".uno:BringToFront"), n));

    // LoadReadonly rejects every slot before postUnoCommand and preserves bytes.
    native.open(readonly, 78);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 2, 20000);
    QVERIFY(opened.last()[5].toBool());
    click(QPoint(2200, 3100));
    QTRY_VERIFY_WITH_TIMEOUT(!graphics.isEmpty() &&
                                 graphics.last()[0].toULongLong() == 78 &&
                                 !graphics.last()[2].toString().isEmpty(),
                             10000);
    QTRY_COMPARE(state(QStringLiteral(".uno:BringToFront")),
                 QStringLiteral("disabled"));
    r = arrangeResults.size();
    n = callbacks.size();
    const auto ro = graphics.last();
    for (const auto &uno : {QStringLiteral(".uno:BringToFront"),
                            QStringLiteral(".uno:ObjectForwardOne"),
                            QStringLiteral(".uno:ObjectBackOne"),
                            QStringLiteral(".uno:SendToBack")}) {
      native.imageArrange(uno, ro[2].toString(), ro[1].toULongLong(), 78, 970);
    }
    QTRY_COMPARE(arrangeResults.size(), r + 4);
    QVERIFY(arrangeResults.last()[7].toString().contains(
        QStringLiteral("writable")));
    for (const auto &uno : {QStringLiteral(".uno:BringToFront"),
                            QStringLiteral(".uno:ObjectForwardOne"),
                            QStringLiteral(".uno:ObjectBackOne"),
                            QStringLiteral(".uno:SendToBack")}) {
      QVERIFY(!receipt(uno, n));
    }
    const auto readonlyAfter = work.path() + "/arrange readonly after.odt";
    native.save(readonlyAfter, 980);
    QTRY_COMPARE(saved.size(), 1);
    QVERIFY(saved.last()[2].toBool());
    QCOMPARE(bytes(readonly), originalReadonly);
    QCOMPARE(bytes(source), originalSource);

    native.shutdown();
    QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 5000);
    QVERIFY(shutdown.last()[0].toBool());
  }
  void imageArrangeWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<QString>("uno");
    QTest::addColumn<QString>("id");
    QTest::addColumn<bool>("selectBottom");
    QTest::newRow("bring-to-front")
        << "bring-to-front" << ".uno:BringToFront"
        << "writer.imageArrangeBringToFront" << true;
    QTest::newRow("forward-one")
        << "forward-one" << ".uno:ObjectForwardOne"
        << "writer.imageArrangeForwardOne" << true;
    QTest::newRow("back-one")
        << "back-one" << ".uno:ObjectBackOne"
        << "writer.imageArrangeBackOne" << false;
    QTest::newRow("send-to-back")
        << "send-to-back" << ".uno:SendToBack"
        << "writer.imageArrangeSendToBack" << false;
  }
  void imageArrangeWorkflow() {
    QFETCH(QString, mode);
    QFETCH(QString, uno);
    QFETCH(QString, id);
    QFETCH(bool, selectBottom);
    const auto dir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto twoFixture = dir.filePath(QStringLiteral("image arrange.odt"));
    const auto prefix = work.path() + "/arrange-" + mode;
    const auto source = prefix + " source 中文.odt";
    QVERIFY(QFile::copy(twoFixture, source));
    const auto bytes = [](const QString &path) {
      QFile f(path);
      return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    const auto originalSource = bytes(source);

    auto config = lm::RuntimeConfig::discover();
    config.profile = prefix + "-profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry registry(&owned);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult);
    QSignalSpy saved(&owned, &lm::DocumentSession::saved);
    QSignalSpy arranged(&owned, &lm::DocumentSession::imageArrangeFinished);
    QSignalSpy invalidated(&owned, &lm::DocumentSession::invalidated);

    auto *action = registry.get(id);
    QVERIFY(action && !action->enabled && !action->checkable);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()
                .value("commandName") == name)
          return true;
      return false;
    };
    int saveCount = 0;
    const auto save = [&](const QString &path) {
      owned.save(QUrl::fromLocalFile(path));
      ++saveCount;
      const int expected = saveCount;
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), expected, 10000);
      QVERIFY(saved.last()[0].toBool());
      QTRY_VERIFY(!owned.dirty());
    };
    const auto click = [&](QPoint pt) {
      owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, pt, 1, 1, 0);
      owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, pt, 1, 1, 0);
    };
    const auto targetPoint = selectBottom ? QPoint(2200, 3100)
                                          : QPoint(4500, 3100);

    owned.open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    QVERIFY(!action->enabled && !owned.imageArrangeAvailable(uno));

    click(targetPoint);
    QTRY_VERIFY_WITH_TIMEOUT(owned.imageArrangeAvailable(uno) && action->enabled,
                             10000);
    const auto baseline = prefix + " baseline.odt";
    const auto applied = prefix + " applied.odt";
    const auto undone = prefix + " undo.odt";
    const auto redone = prefix + " redo.odt";
    const auto reopened = prefix + " reopened.odt";
    save(baseline);
    QTRY_VERIFY(action->enabled);

    const auto arrangeFrom = arranged.size();
    QVERIFY(registry.trigger(id));
    QVERIFY(owned.imageArrangePending() && owned.dirty());
    QVERIFY(!action->enabled);
    QTRY_COMPARE_WITH_TIMEOUT(arranged.size(), arrangeFrom + 1, 10000);
    QVERIFY(arranged.last()[4].toBool());
    QVERIFY(!arranged.last()[5].toBool());
    QVERIFY(arranged.last()[6].toString().isEmpty());
    QVERIFY(!owned.imageArrangePending() && owned.dirty());

    // Already-dirty document Z-order change must explicitly invalidate tiles
    // because LibreOffice does not emit LOK_CALLBACK_INVALIDATE_TILES on
    // stacking-order changes and does not re-emit ModifiedStatus=true.
    if (mode == QStringLiteral("bring-to-front")) {
      const auto reverseId = QStringLiteral("writer.imageArrangeSendToBack");
      QTRY_VERIFY_WITH_TIMEOUT(registry.get(reverseId)->enabled, 10000);
      const int invBefore = invalidated.size();
      const int arrBefore = arranged.size();
      QVERIFY(registry.trigger(reverseId));
      QTRY_COMPARE_WITH_TIMEOUT(arranged.size(), arrBefore + 1, 10000);
      QVERIFY(arranged.last()[4].toBool());
      QVERIFY(invalidated.size() > invBefore);
      // Restore back to BringToFront before saving applied/undo/redo sequence.
      QTRY_VERIFY_WITH_TIMEOUT(action->enabled, 10000);
      const int arrRestore = arranged.size();
      QVERIFY(registry.trigger(id));
      QTRY_COMPARE_WITH_TIMEOUT(arranged.size(), arrRestore + 1, 10000);
      QVERIFY(arranged.last()[4].toBool());
      // Undo the extra 2 steps so baseline->applied is 1 step for Undo/Redo check.
      for (int step = 0; step < 2; ++step) {
        auto uFrom = results.size();
        QTRY_VERIFY(registry.get("edit.undo")->enabled);
        QVERIFY(registry.trigger("edit.undo"));
        QTRY_VERIFY(receipt(".uno:Undo", uFrom));
      }
    }

    // Immediate save while clean/dirty settled.
    save(applied);
    auto n = results.size();
    QTRY_VERIFY(registry.get("edit.undo")->enabled);
    QVERIFY(registry.trigger("edit.undo"));
    QTRY_VERIFY(receipt(".uno:Undo", n));
    save(undone);
    n = results.size();
    QTRY_VERIFY(registry.get("edit.redo")->enabled);
    QVERIFY(registry.trigger("edit.redo"));
    QTRY_VERIFY(receipt(".uno:Redo", n));
    save(redone);
    owned.close();
    QTRY_VERIFY(!owned.ready() && !action->enabled);
    owned.open(QUrl::fromLocalFile(redone));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    save(reopened);

    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_image_arrange.py"),
                  QStringLiteral("--two-images"), mode, baseline, applied,
                  undone, redone, reopened});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    QCOMPARE(bytes(source), originalSource);
  }
  void imageArrangeThreeStepAndBoundaryNoOps() {
    const auto dir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto twoFixture = dir.filePath(QStringLiteral("image arrange.odt"));
    const auto threeFixture =
        dir.filePath(QStringLiteral("image arrange three.odt"));
    const auto layoutFixture =
        dir.filePath(QStringLiteral("layout validation.odt"));
    const auto readonlyFixture =
        dir.filePath(QStringLiteral("readonly image arrange.odt"));
    const auto prefix = work.path() + "/arrange-three";
    const auto threeSource = prefix + " three 中文.odt";
    const auto twoSource = prefix + " two 中文.odt";
    const auto layoutSource = prefix + " layout 中文.odt";
    const auto readonlySource = prefix + " readonly 中文.odt";
    QVERIFY(QFile::copy(threeFixture, threeSource));
    QVERIFY(QFile::copy(twoFixture, twoSource));
    QVERIFY(QFile::copy(layoutFixture, layoutSource));
    QVERIFY(QFile::copy(readonlyFixture, readonlySource));
    const auto bytes = [](const QString &path) {
      QFile f(path);
      return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    const auto readonlyBytes = bytes(readonlySource);

    auto config = lm::RuntimeConfig::discover();
    config.profile = prefix + "-profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry registry(&owned);
    QSignalSpy saved(&owned, &lm::DocumentSession::saved);
    QSignalSpy arranged(&owned, &lm::DocumentSession::imageArrangeFinished);
    int saveCount = 0;
    const auto save = [&](const QString &path) {
      owned.save(QUrl::fromLocalFile(path));
      ++saveCount;
      const int expected = saveCount;
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), expected, 10000);
      QVERIFY(saved.last()[0].toBool());
      QTRY_VERIFY(!owned.dirty());
    };
    const auto click = [&](QPoint pt) {
      owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, pt, 1, 1, 0);
      owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, pt, 1, 1, 0);
    };

    // 1. Three-image 1-step shift (ObjectForwardOne / ObjectBackOne).
    owned.open(QUrl::fromLocalFile(threeSource), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    click(QPoint(2300, 3100)); // ImageA (z=0, x:1985..2835)
    QTRY_VERIFY_WITH_TIMEOUT(
        registry.get(QStringLiteral("writer.imageArrangeForwardOne"))->enabled,
        10000);
    const auto threeBase = prefix + " 3base.odt";
    const auto threeFwd1 = prefix + " 3fwd1.odt";
    const auto threeBack1 = prefix + " 3back1.odt";
    const auto threeBackTop = prefix + " 3backtop.odt";
    save(threeBase);

    auto from = arranged.size();
    QVERIFY(registry.trigger(QStringLiteral("writer.imageArrangeForwardOne")));
    QTRY_COMPARE_WITH_TIMEOUT(arranged.size(), from + 1, 10000);
    QVERIFY(arranged.last()[4].toBool());
    save(threeFwd1);

    // ImageA is now at z=1; ObjectBackOne returns it to z=0.
    QTRY_VERIFY_WITH_TIMEOUT(
        registry.get(QStringLiteral("writer.imageArrangeBackOne"))->enabled,
        10000);
    from = arranged.size();
    QVERIFY(registry.trigger(QStringLiteral("writer.imageArrangeBackOne")));
    QTRY_COMPARE_WITH_TIMEOUT(arranged.size(), from + 1, 10000);
    QVERIFY(arranged.last()[4].toBool());
    save(threeBack1);

    // Select ImageC (z=2, x:5103..5954) and trigger ObjectBackOne -> z=1 (not z=0).
    click(QPoint(5500, 3100));
    QTRY_VERIFY_WITH_TIMEOUT(
        registry.get(QStringLiteral("writer.imageArrangeBackOne"))->enabled,
        10000);
    from = arranged.size();
    QVERIFY(registry.trigger(QStringLiteral("writer.imageArrangeBackOne")));
    QTRY_COMPARE_WITH_TIMEOUT(arranged.size(), from + 1, 10000);
    QVERIFY(arranged.last()[4].toBool());
    save(threeBackTop);

    QProcess oracle3;
    oracle3.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                  {QStringLiteral(LM_TEST_SCRIPTS "/verify_image_arrange.py"),
                   QStringLiteral("--three-images"), threeBase, threeFwd1,
                   threeBack1, threeBackTop});
    QVERIFY(oracle3.waitForFinished(10000));
    QVERIFY2(oracle3.exitCode() == 0,
             oracle3.readAllStandardError().constData());

    // 2. Boundary no-ops on clean 2-image overlap (SendToBack on z=0,
    // BringToFront on z=1) must report unchanged=true, !dirty(), and 0 Undo!
    owned.open(QUrl::fromLocalFile(twoSource), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    click(QPoint(2200, 3100)); // ImageA z=0 (already backmost)
    QTRY_VERIFY_WITH_TIMEOUT(
        registry.get(QStringLiteral("writer.imageArrangeSendToBack"))->enabled,
        10000);
    const auto twoNoopBase = prefix + " 2noop-base.odt";
    const auto twoNoopAfter = prefix + " 2noop-after.odt";
    save(twoNoopBase);
    const auto undoBeforeNoop = owned.undoHistory();
    from = arranged.size();
    QVERIFY(registry.trigger(QStringLiteral("writer.imageArrangeSendToBack")));
    QTRY_COMPARE_WITH_TIMEOUT(arranged.size(), from + 1, 10000);
    QVERIFY(!arranged.last()[4].toBool() && arranged.last()[5].toBool());
    QVERIFY(arranged.last()[6].toString().isEmpty());
    QVERIFY(!owned.dirty() && !owned.dirtyStateUnknown());
    QCOMPARE(owned.undoHistory(), undoBeforeNoop);
    QVERIFY(!registry.get(QStringLiteral("edit.undo"))->enabled);

    click(QPoint(4500, 3100)); // ImageB z=1 (already frontmost)
    QTRY_VERIFY_WITH_TIMEOUT(
        registry.get(QStringLiteral("writer.imageArrangeBringToFront"))->enabled,
        10000);
    from = arranged.size();
    QVERIFY(registry.trigger(QStringLiteral("writer.imageArrangeBringToFront")));
    QTRY_COMPARE_WITH_TIMEOUT(arranged.size(), from + 1, 10000);
    QVERIFY(!arranged.last()[4].toBool() && arranged.last()[5].toBool());
    QVERIFY(arranged.last()[6].toString().isEmpty());
    QVERIFY(!owned.dirty());
    QCOMPARE(owned.undoHistory(), undoBeforeNoop);
    save(twoNoopAfter);

    QProcess oracleNoop2;
    oracleNoop2.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_image_arrange.py"),
         QStringLiteral("--unchanged"), twoNoopBase, twoNoopAfter});
    QVERIFY(oracleNoop2.waitForFinished(10000));
    QVERIFY2(oracleNoop2.exitCode() == 0,
             oracleNoop2.readAllStandardError().constData());

    // 3. Single As-Character image (layout validation.odt) -> unchanged=true,
    // !dirty(), 0 Undo.
    owned.open(QUrl::fromLocalFile(layoutSource), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    click(QPoint(1900, 2100));
    QTRY_VERIFY_WITH_TIMEOUT(
        registry.get(QStringLiteral("writer.imageArrangeBringToFront"))->enabled,
        10000);
    from = arranged.size();
    QVERIFY(registry.trigger(QStringLiteral("writer.imageArrangeBringToFront")));
    QTRY_COMPARE_WITH_TIMEOUT(arranged.size(), from + 1, 10000);
    QVERIFY(!arranged.last()[4].toBool() && arranged.last()[5].toBool());
    QVERIFY(arranged.last()[6].toString().isEmpty());
    QVERIFY(!owned.dirty());
    QVERIFY(!registry.get(QStringLiteral("edit.undo"))->enabled);

    // 4. LoadReadonly blocks all 4 actions & preserves exact file bytes.
    owned.open(QUrl::fromLocalFile(readonlySource), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.readOnly(), 20000);
    click(QPoint(2200, 3100));
    QTRY_VERIFY_WITH_TIMEOUT(!owned.graphicSelectionId().isEmpty(), 10000);
    for (const auto &actionId :
         {QStringLiteral("writer.imageArrangeBringToFront"),
          QStringLiteral("writer.imageArrangeForwardOne"),
          QStringLiteral("writer.imageArrangeBackOne"),
          QStringLiteral("writer.imageArrangeSendToBack")}) {
      auto *act = registry.get(actionId);
      QVERIFY(act && !act->enabled);
      QVERIFY(!owned.imageArrangeAvailable(act->uno));
      QVERIFY(!owned.imageArrange(act->uno, owned.documentEpoch(),
                                  owned.graphicSelectionGeneration()));
    }
    owned.command(QStringLiteral(".uno:BringToFront"));
    QVERIFY(!owned.dirty());
    QCOMPARE(bytes(readonlySource), readonlyBytes);
  }
  void imageAlignNativeGuard() {
    const auto dir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto sourceFixture = dir.filePath(QStringLiteral("image align.odt"));
    const auto readonlyFixture =
        dir.filePath(QStringLiteral("readonly image align.odt"));
    const auto source = work.path() + "/align source 中文.odt";
    const auto readonly = work.path() + "/align readonly 中文.odt";
    QVERIFY(QFile::copy(sourceFixture, source));
    QVERIFY(QFile::copy(readonlyFixture, readonly));
    const auto bytes = [](const QString &path) {
      QFile f(path);
      return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    const auto originalSource = bytes(source);
    const auto originalReadonly = bytes(readonly);
    QVERIFY(!originalSource.isEmpty() && !originalReadonly.isEmpty());

    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/align-native-profile";
    lm::LibreOfficeEngine native(
        config, std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened);
    QSignalSpy callbacks(&native, &lm::LibreOfficeEngine::callback);
    QSignalSpy graphics(&native, &lm::LibreOfficeEngine::graphicContext);
    QSignalSpy alignResults(&native,
                            &lm::LibreOfficeEngine::imageAlignResult);
    QSignalSpy unchanged(&native, &lm::LibreOfficeEngine::editUnchanged);
    QSignalSpy saved(&native, &lm::LibreOfficeEngine::saved);
    QSignalSpy shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < callbacks.size(); ++i)
        if (callbacks[i][1].toInt() == LOK_CALLBACK_UNO_COMMAND_RESULT &&
            QJsonDocument::fromJson(callbacks[i][2].toByteArray())
                    .object()
                    .value("commandName") == name)
          return true;
      return false;
    };
    const auto state = [&](const QString &uno) {
      for (int i = callbacks.size() - 1; i >= 0; --i) {
        const auto c = callbacks[i];
        if (c[1].toInt() == LOK_CALLBACK_STATE_CHANGED &&
            c[2].toByteArray().startsWith(uno.toUtf8() + "="))
          return QString::fromUtf8(c[2].toByteArray().mid(uno.size() + 1));
      }
      return QString();
    };
    const auto click = [&](QPoint point) {
      native.mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, point.x(), point.y(), 1, 1,
                   0);
      native.mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, point.x(), point.y(), 1, 1, 0);
    };

    native.open(source, 77);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000);
    QVERIFY(!opened.last()[5].toBool());

    // Rejected before any graphic is selected.
    native.imageAlign(QStringLiteral(".uno:ObjectAlignLeft"),
                      QStringLiteral("999"), 1, 77, 900);
    QTRY_COMPARE(alignResults.size(), 1);
    QVERIFY(!alignResults.last()[5].toBool() &&
            !alignResults.last()[6].toBool());
    QCOMPARE(unchanged.last()[1].toULongLong(), quint64(900));

    // Select ImageA (floating paragraph-anchored).
    click(QPoint(3400, 3680));
    QTRY_VERIFY_WITH_TIMEOUT(
        !graphics.isEmpty() && !graphics.last()[2].toString().isEmpty(), 10000);
    const auto id = graphics.last()[2].toString();
    const auto token = graphics.last()[1].toULongLong();
    QVERIFY(!graphics.last()[6].toBool());
    QTRY_COMPARE(state(QStringLiteral(".uno:ObjectAlignLeft")),
                 QStringLiteral("false"));

    auto r = alignResults.size();
    auto n = callbacks.size();
    native.imageAlign(QStringLiteral(".uno:ObjectAlignLeft"), id, 0, 77, 920);
    native.imageAlign(QStringLiteral(".uno:ObjectAlignLeft"), id, token + 100,
                      77, 921);
    native.imageAlign(QStringLiteral(".uno:ObjectAlign"), id, token, 77, 922);
    native.imageAlign(QStringLiteral(".uno:ObjectAlignLeft"),
                      QStringLiteral("not-current"), token, 77, 923);
    native.imageAlign(QStringLiteral(".uno:ObjectAlignLeft"), id, token, 76,
                      924);
    QTRY_COMPARE(alignResults.size(), r + 5);
    QVERIFY(!receipt(QStringLiteral(".uno:ObjectAlignLeft"), n));
    QVERIFY(!receipt(QStringLiteral(".uno:ObjectAlign"), n));

    // Raw UNO dispatch must not bypass the typed API.
    r = alignResults.size();
    native.command(QStringLiteral(".uno:ObjectAlignLeft"), {}, 930);
    QTRY_COMPARE(alignResults.size(), r + 1);
    QVERIFY(!alignResults.last()[5].toBool() &&
            !alignResults.last()[6].toBool());
    QVERIFY(alignResults.last()[7].toString().contains(
        QStringLiteral("validated")));
    QVERIFY(!receipt(QStringLiteral(".uno:ObjectAlignLeft"), n));

    // Exercise all 6 Align commands on ImageA; each returns SfxVoidItem
    // success=false yet produces a real undoable mutation.
    const QStringList allUnos{
        QStringLiteral(".uno:ObjectAlignLeft"),
        QStringLiteral(".uno:AlignCenter"),
        QStringLiteral(".uno:ObjectAlignRight"),
        QStringLiteral(".uno:AlignUp"),
        QStringLiteral(".uno:AlignMiddle"),
        QStringLiteral(".uno:AlignDown"),
    };
    for (int i = 0; i < allUnos.size(); ++i) {
      const auto &uno = allUnos.at(i);
      const auto current = graphics.last();
      n = callbacks.size();
      r = alignResults.size();
      native.imageAlign(uno, current[2].toString(),
                        current[1].toULongLong(), 77, 940 + i);
      QTRY_VERIFY(receipt(uno, n));
      QTRY_COMPARE(alignResults.size(), r + 1);
      const auto res = alignResults.last();
      QCOMPARE(res[1].toULongLong(), quint64(940 + i));
      QCOMPARE(res[4].toString(), uno);
      QVERIFY(res[5].toBool());
      QVERIFY(!res[6].toBool());
      QVERIFY(res[7].toString().isEmpty());
      if (i < 3) {
        QTRY_COMPARE(state(uno), QStringLiteral("true"));
      } else {
        QTRY_COMPARE(state(uno), QStringLiteral("false"));
      }
    }

    // Deselect to text cursor: horizontal =true resets to =false, stale token
    // is rejected without UNO_COMMAND_RESULT.
    const auto stale = graphics.last();
    click(QPoint(1600, 1450));
    QTRY_VERIFY_WITH_TIMEOUT(
        !graphics.isEmpty() && graphics.last()[2].toString().isEmpty(), 10000);
    QTRY_COMPARE(state(QStringLiteral(".uno:ObjectAlignRight")),
                 QStringLiteral("false"));
    r = alignResults.size();
    n = callbacks.size();
    native.imageAlign(QStringLiteral(".uno:ObjectAlignLeft"),
                      stale[2].toString(), stale[1].toULongLong(), 77, 960);
    QTRY_COMPARE(alignResults.size(), r + 1);
    QVERIFY(!alignResults.last()[5].toBool() &&
            !alignResults.last()[6].toBool());
    QVERIFY(!receipt(QStringLiteral(".uno:ObjectAlignLeft"), n));

    // LoadReadonly rejects every slot before postUnoCommand and preserves bytes.
    native.open(readonly, 78);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 2, 20000);
    QVERIFY(opened.last()[5].toBool());
    click(QPoint(3400, 3680));
    QTRY_VERIFY_WITH_TIMEOUT(!graphics.isEmpty() &&
                                 graphics.last()[0].toULongLong() == 78 &&
                                 !graphics.last()[2].toString().isEmpty(),
                             10000);
    r = alignResults.size();
    n = callbacks.size();
    const auto ro = graphics.last();
    for (const auto &uno : allUnos)
      native.imageAlign(uno, ro[2].toString(), ro[1].toULongLong(), 78, 970);
    QTRY_COMPARE(alignResults.size(), r + 6);
    QVERIFY(alignResults.last()[7].toString().contains(
        QStringLiteral("writable")));
    for (const auto &uno : allUnos)
      QVERIFY(!receipt(uno, n));
    const auto readonlyAfter = work.path() + "/align readonly after.odt";
    native.save(readonlyAfter, 980);
    QTRY_COMPARE(saved.size(), 1);
    QVERIFY(saved.last()[2].toBool());
    QCOMPARE(bytes(readonly), originalReadonly);
    QCOMPARE(bytes(source), originalSource);

    native.shutdown();
    QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 5000);
    QVERIFY(shutdown.last()[0].toBool());
  }
  void imageAlignWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<QString>("uno");
    QTest::addColumn<QString>("id");
    QTest::addColumn<bool>("horizontal");
    QTest::newRow("left")
        << "left" << ".uno:ObjectAlignLeft" << "writer.imageAlignLeft" << true;
    QTest::newRow("center")
        << "center" << ".uno:AlignCenter" << "writer.imageAlignCenter" << true;
    QTest::newRow("right")
        << "right" << ".uno:ObjectAlignRight" << "writer.imageAlignRight" << true;
    QTest::newRow("top")
        << "top" << ".uno:AlignUp" << "writer.imageAlignTop" << false;
    QTest::newRow("middle")
        << "middle" << ".uno:AlignMiddle" << "writer.imageAlignMiddle" << false;
    QTest::newRow("bottom")
        << "bottom" << ".uno:AlignDown" << "writer.imageAlignBottom" << false;
  }
  void imageAlignWorkflow() {
    QFETCH(QString, mode);
    QFETCH(QString, uno);
    QFETCH(QString, id);
    QFETCH(bool, horizontal);
    const auto dir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto fixture = dir.filePath(QStringLiteral("image align.odt"));
    const auto prefix = work.path() + "/align-" + mode;
    const auto source = prefix + " source 中文.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile f(path);
      return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    const auto originalSource = bytes(source);

    auto config = lm::RuntimeConfig::discover();
    config.profile = prefix + "-profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry registry(&owned);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult);
    QSignalSpy saved(&owned, &lm::DocumentSession::saved);
    QSignalSpy aligned(&owned, &lm::DocumentSession::imageAlignFinished);
    QSignalSpy invalidated(&owned, &lm::DocumentSession::invalidated);

    auto *action = registry.get(id);
    QVERIFY(action && !action->enabled && action->checkable == horizontal &&
            !action->checked);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()
                .value("commandName") == name)
          return true;
      return false;
    };
    int saveCount = 0;
    const auto save = [&](const QString &path) {
      owned.save(QUrl::fromLocalFile(path));
      ++saveCount;
      const int expected = saveCount;
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), expected, 10000);
      QVERIFY(saved.last()[0].toBool());
      QTRY_VERIFY(!owned.dirty());
    };
    const auto click = [&](QPoint pt) {
      owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, pt, 1, 1, 0);
      owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, pt, 1, 1, 0);
    };

    owned.open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    QVERIFY(!action->enabled && !owned.imageAlignAvailable(uno));

    click(QPoint(3400, 3680));
    QTRY_VERIFY_WITH_TIMEOUT(owned.imageAlignAvailable(uno) && action->enabled,
                             10000);
    QVERIFY(!owned.graphicSelectionAsChar());
    const auto baseline = prefix + " baseline.odt";
    const auto applied = prefix + " applied.odt";
    const auto undone = prefix + " undo.odt";
    const auto redone = prefix + " redo.odt";
    const auto reopened = prefix + " reopened.odt";
    save(baseline);
    QTRY_VERIFY(action->enabled);

    const auto alignFrom = aligned.size();
    QVERIFY(registry.trigger(id));
    QVERIFY(owned.imageAlignPending() && owned.dirty());
    QVERIFY(!action->enabled);
    QTRY_COMPARE_WITH_TIMEOUT(aligned.size(), alignFrom + 1, 10000);
    QVERIFY(aligned.last()[4].toBool());
    QVERIFY(!aligned.last()[5].toBool());
    QVERIFY(aligned.last()[6].toString().isEmpty());
    QVERIFY(!owned.imageAlignPending() && owned.dirty());
    if (horizontal) {
      QTRY_VERIFY(action->checked);
    } else {
      QVERIFY(!action->checkable && !action->checked);
    }

    save(applied);
    auto n = results.size();
    QTRY_VERIFY(registry.get("edit.undo")->enabled);
    QVERIFY(registry.trigger("edit.undo"));
    QTRY_VERIFY(receipt(".uno:Undo", n));
    QTRY_VERIFY_WITH_TIMEOUT(!owned.graphicSelectionId().isEmpty() &&
                                 owned.imageAlignAvailable(uno) &&
                                 action->enabled,
                             10000);
    if (horizontal)
      QTRY_VERIFY(!action->checked);
    save(undone);
    n = results.size();
    QTRY_VERIFY(registry.get("edit.redo")->enabled);
    QVERIFY(registry.trigger("edit.redo"));
    QTRY_VERIFY(receipt(".uno:Redo", n));
    QTRY_VERIFY_WITH_TIMEOUT(!owned.graphicSelectionId().isEmpty() &&
                                 owned.imageAlignAvailable(uno) &&
                                 action->enabled,
                             10000);
    if (horizontal) {
      const auto diag = [&] {
        return QStringLiteral(
                   "mode=%1 id=%2 gen=%3 asChar=%4 avail=%5 checked=%6 value=%7")
            .arg(mode)
            .arg(owned.graphicSelectionId())
            .arg(owned.graphicSelectionGeneration())
            .arg(owned.graphicSelectionAsChar())
            .arg(owned.imageAlignAvailable(uno))
            .arg(action->checked)
            .arg(action->value);
      };
      QTRY_VERIFY2(action->checked, qPrintable(diag()));
    }
    save(redone);
    owned.close();
    QTRY_VERIFY(!owned.ready() && !action->enabled && !action->checked);
    owned.open(QUrl::fromLocalFile(redone));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    save(reopened);

    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_image_align.py"),
                  QStringLiteral("--aligned"), mode, baseline, applied, undone,
                  redone, reopened});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    QCOMPARE(bytes(source), originalSource);

    // Already-dirty document alignment must explicitly invalidate tiles
    // because LibreOffice emits 0 LOK_CALLBACK_INVALIDATE_TILES callbacks.
    if (mode == QStringLiteral("left")) {
      click(QPoint(2200, 3680));
      const auto reverseId = QStringLiteral("writer.imageAlignRight");
      QTRY_VERIFY_WITH_TIMEOUT(registry.get(reverseId)->enabled, 10000);
      const int invBefore = invalidated.size();
      const int arrBefore = aligned.size();
      QVERIFY(registry.trigger(reverseId));
      QTRY_COMPARE_WITH_TIMEOUT(aligned.size(), arrBefore + 1, 10000);
      QVERIFY(aligned.last()[4].toBool());
      QVERIFY(invalidated.size() > invBefore);
      QTRY_VERIFY(!action->checked && registry.get(reverseId)->checked);
      QTRY_VERIFY_WITH_TIMEOUT(action->enabled, 10000);
      const int invSecond = invalidated.size();
      const int arrSecond = aligned.size();
      QVERIFY(registry.trigger(id));
      QTRY_COMPARE_WITH_TIMEOUT(aligned.size(), arrSecond + 1, 10000);
      QVERIFY(aligned.last()[4].toBool());
      QVERIFY(invalidated.size() > invSecond);
      QTRY_VERIFY(action->checked && !registry.get(reverseId)->checked);
    }
  }
  void imageAlignAsCharAndNoOps() {
    const auto dir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto paraFixture = dir.filePath(QStringLiteral("image align.odt"));
    const auto asCharFixture =
        dir.filePath(QStringLiteral("image align aschar.odt"));
    const auto readonlyFixture =
        dir.filePath(QStringLiteral("readonly image align.odt"));
    const auto prefix = work.path() + "/align-edge";
    const auto paraSource = prefix + " para 中文.odt";
    const auto asCharSource = prefix + " aschar 中文.odt";
    const auto readonlySource = prefix + " readonly 中文.odt";
    QVERIFY(QFile::copy(paraFixture, paraSource));
    QVERIFY(QFile::copy(asCharFixture, asCharSource));
    QVERIFY(QFile::copy(readonlyFixture, readonlySource));
    const auto bytes = [](const QString &path) {
      QFile f(path);
      return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    const auto readonlyBytes = bytes(readonlySource);

    auto config = lm::RuntimeConfig::discover();
    config.profile = prefix + "-profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry registry(&owned);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult);
    QSignalSpy saved(&owned, &lm::DocumentSession::saved);
    QSignalSpy aligned(&owned, &lm::DocumentSession::imageAlignFinished);
    int saveCount = 0;
    const auto save = [&](const QString &path) {
      owned.save(QUrl::fromLocalFile(path));
      ++saveCount;
      const int expected = saveCount;
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), expected, 10000);
      QVERIFY(saved.last()[0].toBool());
      QTRY_VERIFY(!owned.dirty());
    };
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()
                .value("commandName") == name)
          return true;
      return false;
    };
    const auto click = [&](QPoint pt) {
      owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, pt, 1, 1, 0);
      owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, pt, 1, 1, 0);
    };

    // 1. As Character image: horizontal 3 disabled, vertical 3 enabled;
    // AlignUp already top is a clean no-op; AlignMiddle (+1 Undo even without
    // GRAPHIC_SELECTION delta) & AlignDown + Undo round-trip cleanly.
    owned.open(QUrl::fromLocalFile(asCharSource), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    click(QPoint(2800, 2500));
    QTRY_VERIFY_WITH_TIMEOUT(
        owned.graphicSelectionAsChar() &&
            registry.get(QStringLiteral("writer.imageAlignTop"))->enabled,
        10000);
    for (const auto &hId : {QStringLiteral("writer.imageAlignLeft"),
                            QStringLiteral("writer.imageAlignCenter"),
                            QStringLiteral("writer.imageAlignRight")}) {
      auto *act = registry.get(hId);
      QVERIFY(act && !act->enabled && !act->checked);
      QVERIFY(!owned.imageAlignAvailable(act->uno));
      QVERIFY(!owned.imageAlign(act->uno, owned.documentEpoch(),
                                owned.graphicSelectionGeneration()));
    }
    const auto asCharBase = prefix + " aschar-base.odt";
    const auto asCharMiddle = prefix + " aschar-middle.odt";
    const auto asCharBottom = prefix + " aschar-bottom.odt";
    const auto asCharUndo = prefix + " aschar-undo.odt";
    save(asCharBase);

    auto from = aligned.size();
    const auto undoBeforeAsChar = owned.undoHistory();
    QVERIFY(registry.trigger(QStringLiteral("writer.imageAlignTop")));
    QTRY_COMPARE_WITH_TIMEOUT(aligned.size(), from + 1, 10000);
    QVERIFY(!aligned.last()[4].toBool() && aligned.last()[5].toBool());
    QVERIFY(aligned.last()[6].toString().isEmpty());
    QVERIFY(!owned.dirty() && !owned.dirtyStateUnknown());
    QCOMPARE(owned.undoHistory(), undoBeforeAsChar);

    from = aligned.size();
    QVERIFY(registry.trigger(QStringLiteral("writer.imageAlignMiddle")));
    QTRY_COMPARE_WITH_TIMEOUT(aligned.size(), from + 1, 10000);
    QVERIFY(aligned.last()[4].toBool() && !aligned.last()[5].toBool());
    QVERIFY(!registry.get(QStringLiteral("writer.imageAlignMiddle"))->checked);
    save(asCharMiddle);

    from = aligned.size();
    QVERIFY(registry.trigger(QStringLiteral("writer.imageAlignBottom")));
    QTRY_COMPARE_WITH_TIMEOUT(aligned.size(), from + 1, 10000);
    QVERIFY(aligned.last()[4].toBool() && !aligned.last()[5].toBool());
    save(asCharBottom);

    auto uFrom = results.size();
    QTRY_VERIFY(registry.get(QStringLiteral("edit.undo"))->enabled);
    QVERIFY(registry.trigger(QStringLiteral("edit.undo")));
    QTRY_VERIFY(receipt(QStringLiteral(".uno:Undo"), uFrom));
    save(asCharUndo);

    QProcess oracleAsChar;
    oracleAsChar.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_image_align.py"),
         QStringLiteral("--as-char"), asCharBase, asCharMiddle, asCharBottom,
         asCharUndo});
    QVERIFY(oracleAsChar.waitForFinished(10000));
    QVERIFY2(oracleAsChar.exitCode() == 0,
             oracleAsChar.readAllStandardError().constData());

    // 2. Clean already-aligned no-ops on floating image (Left on left, Top on
    // top) must neutralize Core's spurious ModifiedStatus=true and report
    // unchanged=true, !dirty(), 0 Undo.
    owned.open(QUrl::fromLocalFile(paraSource), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    click(QPoint(3400, 3680));
    QTRY_VERIFY_WITH_TIMEOUT(
        registry.get(QStringLiteral("writer.imageAlignLeft"))->enabled, 10000);
    from = aligned.size();
    QVERIFY(registry.trigger(QStringLiteral("writer.imageAlignLeft")));
    QTRY_COMPARE_WITH_TIMEOUT(aligned.size(), from + 1, 10000);
    QVERIFY(aligned.last()[4].toBool());
    from = aligned.size();
    QVERIFY(registry.trigger(QStringLiteral("writer.imageAlignTop")));
    QTRY_COMPARE_WITH_TIMEOUT(aligned.size(), from + 1, 10000);
    QVERIFY(aligned.last()[4].toBool());
    const auto noopBase = prefix + " noop-base.odt";
    const auto noopAfter = prefix + " noop-after.odt";
    save(noopBase);
    QTRY_VERIFY(!owned.dirty());
    const auto undoBeforeNoop = owned.undoHistory();
    QTRY_VERIFY(registry.get(QStringLiteral("writer.imageAlignLeft"))->checked);

    for (const auto &noopId : {QStringLiteral("writer.imageAlignLeft"),
                                QStringLiteral("writer.imageAlignTop")}) {
      from = aligned.size();
      QVERIFY(registry.trigger(noopId));
      QTRY_COMPARE_WITH_TIMEOUT(aligned.size(), from + 1, 10000);
      QVERIFY(!aligned.last()[4].toBool() && aligned.last()[5].toBool());
      QVERIFY(aligned.last()[6].toString().isEmpty());
      QVERIFY(!owned.dirty() && !owned.dirtyStateUnknown());
      QCOMPARE(owned.undoHistory(), undoBeforeNoop);
    }
    save(noopAfter);

    QProcess oracleNoop;
    oracleNoop.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_image_align.py"),
         QStringLiteral("--unchanged"), noopBase, noopAfter});
    QVERIFY(oracleNoop.waitForFinished(10000));
    QVERIFY2(oracleNoop.exitCode() == 0,
             oracleNoop.readAllStandardError().constData());

    // 3. LoadReadonly blocks all 6 actions & preserves exact file bytes.
    owned.open(QUrl::fromLocalFile(readonlySource), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.readOnly(), 20000);
    click(QPoint(3400, 3680));
    QTRY_VERIFY_WITH_TIMEOUT(!owned.graphicSelectionId().isEmpty(), 10000);
    for (const auto &actionId :
         {QStringLiteral("writer.imageAlignLeft"),
          QStringLiteral("writer.imageAlignCenter"),
          QStringLiteral("writer.imageAlignRight"),
          QStringLiteral("writer.imageAlignTop"),
          QStringLiteral("writer.imageAlignMiddle"),
          QStringLiteral("writer.imageAlignBottom")}) {
      auto *act = registry.get(actionId);
      QVERIFY(act && !act->enabled && !act->checked);
      QVERIFY(!owned.imageAlignAvailable(act->uno));
      QVERIFY(!owned.imageAlign(act->uno, owned.documentEpoch(),
                                owned.graphicSelectionGeneration()));
    }
    owned.command(QStringLiteral(".uno:ObjectAlignLeft"));
    QVERIFY(!owned.dirty());
    QCOMPARE(bytes(readonlySource), readonlyBytes);
  }
  void embeddedImageCrashRecovery() {
#ifdef Q_OS_UNIX
    const QList<QPair<QString, QByteArray>> formats{
        {QStringLiteral(".png"), QByteArrayLiteral("PNG")},
        {QStringLiteral(".JPEG"), QByteArrayLiteral("JPEG")},
    };
    const auto dir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto fixture = dir.filePath("mixed script formatting.odt");
    const auto bytes = [](const QString &path) {
      QFile f(path);
      if (!f.open(QIODevice::ReadOnly))
        return QByteArray();
      return f.readAll();
    };
    for (const auto &entry : formats) {
      const QString suffix = entry.first;
      const QByteArray encoding = entry.second;
      QTemporaryDir imageFiles(work.path() + "/image-api-fault-XXXXXX");
      QVERIFY(imageFiles.isValid());
      const auto source = imageFiles.path() + "/image source 中文.odt";
      QVERIFY(QFile::copy(fixture, source));
      const auto original = bytes(source);
      QVERIFY(!original.isEmpty());
      const auto imagePath = imageFiles.path() + "/图像 sample" + suffix;
      QImage image(240, 120, QImage::Format_ARGB32);
      image.fill(QColor(220, 32, 48));
      for (int y = 0; y < image.height(); ++y)
        for (int x = 120; x < image.width(); ++x)
          image.setPixelColor(x, y, QColor(32, 180, 96));
      QVERIFY(image.save(imagePath, encoding.constData()));
      auto config = lm::RuntimeConfig::discover();
      config.profile = imageFiles.path() + "/image-api-fault-profile";
      lm::DocumentSession owned(config);
      QSignalSpy rejected(&owned, &lm::DocumentSession::imageInsertionRejected);
      owned.open(QUrl::fromLocalFile(source));
      QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.imageInsertionAvailable(),
                               20000);
      const auto pid = owned.engineProcessId();
      QVERIFY(pid > 0);
      QVERIFY(::kill(pid, SIGSTOP) == 0);
      auto resume = qScopeGuard([&] { ::kill(pid, SIGCONT); });
      // The current UI context is still the old caret while the helper is stopped.
      // Revalidate on the native side after the queued navigation actually executes.
      owned.command(".uno:GoToEndOfDoc");
      const auto n = rejected.size();
      QVERIFY(owned.insertImage(QUrl::fromLocalFile(imagePath),
                                owned.documentEpoch()));
      QVERIFY(::kill(pid, SIGCONT) == 0);
      resume.dismiss();
      QTRY_COMPARE_WITH_TIMEOUT(rejected.size(), n + 1, 10000);
      QVERIFY(owned.ready());
      QCOMPARE(bytes(source), original);
      // Unknown navigation dirty may be conservative; the rejected image never mutates.
      owned.open(QUrl::fromLocalFile(source), true);
      QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.imageInsertionAvailable(),
                               20000);
    }
#else
    QSKIP("Helper signal fault injection requires Unix");
#endif
  }
  void imageReplacementCrashRecovery() {
#ifdef Q_OS_UNIX
    const QList<QPair<QString, QByteArray>> formats{
        {QStringLiteral(".png"), QByteArrayLiteral("PNG")},
        {QStringLiteral(".jpeg"), QByteArrayLiteral("JPEG")},
    };
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    for (const auto &entry : formats) {
      const QString suffix = entry.first;
      const QByteArray format = entry.second;
      QTemporaryDir replacementFiles(work.path() + "/image-replacement-fault-XXXXXX");
      QVERIFY(replacementFiles.isValid());
      const auto source = replacementFiles.path() + "/replacement source 中文.odt";
      const auto originalImage = replacementFiles.path() + "/replacement original.png";
      const auto replacementImage = replacementFiles.path() + "/replacement new" + suffix;
      QVERIFY(QFile::copy(fixture, source));
      QImage original(240, 120, QImage::Format_ARGB32);
      original.fill(QColor(220, 32, 48));
      QImage replacement(180, 180, QImage::Format_ARGB32);
      replacement.fill(QColor(32, 96, 220));
      QVERIFY(original.save(originalImage, "PNG"));
      QVERIFY(replacement.save(replacementImage, format.constData()));
      auto config = lm::RuntimeConfig::discover();
      config.profile = replacementFiles.path() + "/replacement-fault-profile";
      lm::DocumentSession owned(config);
      lm::CommandRegistry registry(&owned);
      QSignalSpy results(&owned, &lm::DocumentSession::commandResult);
      const auto receipt = [&](const QString &name, int from) {
        for (int i = from; i < results.size(); ++i)
          if (QJsonDocument::fromJson(results[i][0].toByteArray())
                  .object()
                  .value("commandName") == name)
            return true;
        return false;
      };
      auto *action = registry.get("writer.replaceImage");
      QVERIFY(action && !action->enabled);
      // A helper exit while the typed edit is pending must retain dirty/recovery
      // protection and clear the in-flight replacement reservation.
      owned.open(QUrl::fromLocalFile(source), true);
      QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.imageInsertionAvailable(),
                               20000);
      auto from = results.size();
      owned.command(".uno:GoToEndOfDoc");
      QTRY_VERIFY(receipt(".uno:GoToEndOfDoc", from));
      from = results.size();
      QVERIFY(owned.insertImage(QUrl::fromLocalFile(originalImage),
                                owned.documentEpoch()));
      QTRY_VERIFY(receipt(".uno:InsertGraphic", from));
      QTRY_VERIFY(owned.imageReplacementAvailable());
      const auto pid = owned.engineProcessId();
      QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
      auto resume = qScopeGuard([&] { ::kill(pid, SIGCONT); });
      QVERIFY(owned.replaceImage(QUrl::fromLocalFile(replacementImage),
                                 owned.documentEpoch(),
                                 owned.graphicSelectionGeneration()));
      QVERIFY(owned.imageReplacementPending() && owned.dirty());
      QVERIFY(::kill(pid, SIGKILL) == 0);
      resume.dismiss();
      QTRY_VERIFY_WITH_TIMEOUT(owned.recoveryRequired() && !owned.ready(),
                               10000);
      QVERIFY(owned.dirty() && !owned.imageReplacementPending() &&
              !action->enabled);
    }
#else
    QSKIP("Helper signal fault injection requires Unix");
#endif
  }
  void imageWrapCrashRecovery() {
#ifdef Q_OS_UNIX
    const QString uno = QStringLiteral(".uno:WrapOff");
    const QString id = QStringLiteral("writer.imageWrapNone");
    const auto dir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto fixture = dir.filePath("mixed script formatting.odt");
    const auto prefix = work.path() + "/wrap-fault-none";
    const auto source = prefix + " source 中文.odt";
    const auto png = prefix + " 图像.png";
    QVERIFY(QFile::copy(fixture, source));
    QImage image(240, 120, QImage::Format_ARGB32);
    image.fill(QColor(220, 32, 48));
    for (int y = 0; y < 120; ++y)
      for (int x = 120; x < 240; ++x)
        image.setPixelColor(x, y, QColor(32, 180, 96));
    QVERIFY(image.save(png, "PNG"));
    const auto bytes = [](const QString &path) {
      QFile f(path);
      if (!f.open(QIODevice::ReadOnly))
        return QByteArray();
      return f.readAll();
    };
    const auto original = bytes(source);
    auto config = lm::RuntimeConfig::discover();
    config.profile = prefix + " profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry registry(&owned);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult);
    auto *action = registry.get(id);
    QVERIFY(action);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()
                .value("commandName") == name)
          return true;
      return false;
    };
    owned.open(QUrl::fromLocalFile(source), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.imageInsertionAvailable(),
                             20000);
    auto n = results.size();
    owned.command(".uno:GoToEndOfDoc");
    QTRY_VERIFY(receipt(".uno:GoToEndOfDoc", n));
    QTRY_VERIFY(owned.imageInsertionAvailable() &&
                owned.surroundingText() == QStringLiteral("Beta 字体测试。") &&
                owned.cursorPosition() == 10);
    n = results.size();
    QVERIFY(owned.insertImage(QUrl::fromLocalFile(png), owned.documentEpoch()));
    QTRY_VERIFY(receipt(".uno:InsertGraphic", n));
    QTRY_VERIFY(owned.imageWrapAvailable(uno));
    const auto pid = owned.engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([&] { ::kill(pid, SIGCONT); });
    QVERIFY(owned.imageWrap(uno, owned.documentEpoch()));
    QVERIFY(owned.dirty());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(owned.recoveryRequired() && !owned.ready(), 10000);
    QVERIFY(owned.dirty() && !action->enabled);
    QSignalSpy protection(&owned, &lm::DocumentSession::protectedAction);
    owned.close();
    QCOMPARE(protection.size(), 1);
    owned.open(QUrl::fromLocalFile(source), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    QVERIFY(!owned.dirty() && !owned.imageWrapAvailable(uno));
    QCOMPARE(bytes(source), original);
#else
    QSKIP("Helper signal fault injection requires Unix");
#endif
  }
  void imageResizeCrashRecovery() {
#ifdef Q_OS_UNIX
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto prefix = work.path() + "/resize-fault";
    const auto source = prefix + " source 中文.odt";
    const auto png = prefix + " image.png";
    QVERIFY(QFile::copy(fixture, source));
    QImage image(240, 120, QImage::Format_ARGB32);
    image.fill(QColor(42, 94, 210));
    for (int y = 16; y < 104; ++y)
      for (int x = 120; x < 224; ++x)
        image.setPixelColor(x, y, QColor(242, 172, 36));
    QVERIFY(image.save(png, "PNG"));
    auto config = lm::RuntimeConfig::discover();
    config.profile = prefix + " profile";
    lm::DocumentSession owned(config);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()
                .value("commandName") == name)
          return true;
      return false;
    };
    owned.open(QUrl::fromLocalFile(source), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.imageInsertionAvailable(),
                             20000);
    auto n = results.size();
    owned.command(".uno:GoToEndOfDoc");
    QTRY_VERIFY(receipt(".uno:GoToEndOfDoc", n));
    n = results.size();
    QVERIFY(owned.insertImage(QUrl::fromLocalFile(png),
                              owned.documentEpoch()));
    QTRY_VERIFY(receipt(".uno:InsertGraphic", n));
    QTRY_VERIFY(owned.imageResizeAvailable());
    const auto pid = owned.engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([&] { ::kill(pid, SIGCONT); });
    const auto crashHandle =
        owned.graphicSelectionHandles().at(7).toPoint();
    QVERIFY(owned.resizeImage(8, crashHandle,
                              crashHandle - QPoint(720, 360),
                              owned.documentEpoch(),
                              owned.graphicSelectionGeneration(),
                              owned.graphicSelectionId()));
    QVERIFY(owned.imageResizePending() && owned.dirty());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(owned.recoveryRequired() && !owned.ready(),
                             10000);
    QVERIFY(owned.dirty() && !owned.imageResizePending() &&
            !owned.imageResizeAvailable());
#else
    QSKIP("Helper signal fault injection requires Unix");
#endif
  }
  void imageAnchorCrashRecovery() {
#ifdef Q_OS_UNIX
    const QString uno = QStringLiteral(".uno:SetAnchorToPara");
    const QString id = QStringLiteral("writer.imageAnchorParagraph");
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto prefix = work.path() + "/anchor-fault-paragraph";
    const auto source = prefix + " source 中文.odt";
    const auto png = prefix + " image.png";
    QVERIFY(QFile::copy(fixture, source));
    QImage image(240, 120, QImage::Format_ARGB32);
    image.fill(QColor(62, 92, 212));
    for (int y = 20; y < 100; ++y)
      for (int x = 120; x < 220; ++x)
        image.setPixelColor(x, y, QColor(242, 174, 38));
    QVERIFY(image.save(png, "PNG"));
    auto config = lm::RuntimeConfig::discover();
    config.profile = prefix + " profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry registry(&owned);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult);
    auto *action = registry.get(id);
    QVERIFY(action);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()
                .value("commandName") == name)
          return true;
      return false;
    };
    owned.open(QUrl::fromLocalFile(source), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.imageInsertionAvailable(),
                             20000);
    auto n = results.size();
    owned.command(".uno:GoToEndOfDoc");
    QTRY_VERIFY(receipt(".uno:GoToEndOfDoc", n));
    n = results.size();
    QVERIFY(owned.insertImage(QUrl::fromLocalFile(png),
                              owned.documentEpoch()));
    QTRY_VERIFY(receipt(".uno:InsertGraphic", n));
    QTRY_VERIFY(owned.imageAnchorAvailable(uno));
    const auto pid = owned.engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([&] { ::kill(pid, SIGCONT); });
    QVERIFY(owned.imageAnchor(uno, owned.documentEpoch(),
                              owned.graphicSelectionGeneration()));
    QVERIFY(owned.dirty());
    const auto commandFrom = results.size();
    owned.command(".uno:Bold");
    QCOMPARE(results.size(), commandFrom);
    QVERIFY(owned.imageAnchorError().contains("finish"));
    QVERIFY(::kill(pid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(owned.recoveryRequired() && !owned.ready(),
                             10000);
    QVERIFY(owned.dirty() && !owned.imageAnchorPending() &&
            !action->enabled);
    QSignalSpy protection(&owned, &lm::DocumentSession::protectedAction);
    owned.close();
    QCOMPARE(protection.size(), 1);
#else
    QSKIP("Helper signal fault injection requires Unix");
#endif
  }
};
QTEST_MAIN(ImageTests)
#include "ImageTests.moc"
