#include "LibreOfficeEngine.h"
#include <LibreOfficeKit/LibreOfficeKit.h>
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <LibreOfficeKit/LibreOfficeKitInit.h>
#include <QDir>
#include <QElapsedTimer>
#include <QUrl>
#include <cstdlib>
namespace lm {
void LibreOfficeEngine::OfficeDelete::operator()(LibreOfficeKit *p) const {
  if (p)
    p->pClass->destroy(p);
}
void LibreOfficeEngine::DocumentDelete::operator()(
    LibreOfficeKitDocument *p) const {
  if (p) {
    p->pClass->registerCallback(p, nullptr, nullptr);
    p->pClass->destroy(p);
  }
}
LibreOfficeEngine::LibreOfficeEngine(
    RuntimeConfig c, std::shared_ptr<std::atomic<quint64>> latest)
    : m_config(std::move(c)), m_latest(std::move(latest)) {}
LibreOfficeEngine::~LibreOfficeEngine() { shutdown(); }
void LibreOfficeEngine::shutdown() {
  close();
  m_office.reset();
  m_contexts.clear();
}
void LibreOfficeEngine::onCallback(int type, const char *payload, void *data) {
  auto *c = static_cast<CallbackContext *>(data);
  emit c->engine->callback(c->epoch, type, QByteArray(payload ? payload : ""));
}
void LibreOfficeEngine::open(const QString &path, quint64 epoch) {
  close();
  m_epoch = epoch;
  QElapsedTimer clock;
  clock.start();
  if (const auto error = m_config.validate(); !error.isEmpty()) {
    emit failed(epoch, error);
    return;
  }
  if (!m_office) {
    if (!QDir().mkpath(m_config.profile)) {
      emit failed(epoch, "Cannot create isolated profile");
      return;
    }
    m_config.configureEnvironment();
    m_office.reset(lok_init_2(
        (m_config.root + "/program").toUtf8().constData(),
        QUrl::fromLocalFile(m_config.profile).toEncoded().constData()));
    if (!m_office) {
      emit failed(epoch, "LibreOfficeKit initialization failed");
      return;
    }
  }
  auto *o = m_office.get();
  m_document.reset(o->pClass->documentLoad(
      o, QUrl::fromLocalFile(path).toEncoded().constData()));
  if (!m_document) {
    char *error = o->pClass->getError(o);
    emit failed(epoch,
                QString::fromUtf8(error ? error : "Document load failed"));
    if (error)
      o->pClass->freeError(error);
    return;
  }
  auto *d = m_document.get();
  d->pClass->initializeForRendering(d,
                                    "{\"Author\":{\"type\":\"string\","
                                    "\"value\":\"Architecture Validation\"}}");
  auto context =
      std::make_unique<CallbackContext>(CallbackContext{this, epoch});
  d->pClass->registerCallback(d, onCallback, context.get());
  m_contexts.push_back(
      std::move(context)); // Retain immutable contexts until office teardown.
  long w = 0, h = 0;
  d->pClass->getDocumentSize(d, &w, &h);
  char *version = o->pClass->getVersionInfo(o);
  emit opened(epoch, QSize(int(w), int(h)), d->pClass->getParts(d),
              clock.nsecsElapsed() / 1e6, QString::fromUtf8(version));
  free(version);
}
void LibreOfficeEngine::close() { m_document.reset(); }
void LibreOfficeEngine::paint(const QList<TileRequest> &requests, quint64 epoch,
                              quint64 ticket, quint64 revision) {
  if (!m_document || epoch != m_epoch)
    return;
  QElapsedTimer clock;
  clock.start();
  TileBatch result;
  auto *d = m_document.get();
  for (const auto &r : requests) {
    if (m_latest->load() != ticket)
      break;
    QImage image(r.pixels, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::white);
    d->pClass->paintTile(d, image.bits(), r.pixels.width(), r.pixels.height(),
                         r.twips.x(), r.twips.y(), r.twips.width(),
                         r.twips.height());
    if (d->pClass->getTileMode(d) == LOK_TILEMODE_RGBA)
      image = image.rgbSwapped();
    result.push_back({r.key, image});
  }
  emit tiles(epoch, ticket, revision, result, clock.nsecsElapsed() / 1e6);
}
void LibreOfficeEngine::command(const QString &uno, const QByteArray &args) {
  if (auto *d = m_document.get())
    d->pClass->postUnoCommand(d, uno.toUtf8().constData(),
                              args.isEmpty() ? nullptr : args.constData(),
                              true);
}
void LibreOfficeEngine::key(int type, int character, int code) {
  if (auto *d = m_document.get())
    d->pClass->postKeyEvent(d, type, character, code);
}
void LibreOfficeEngine::mouse(int type, int x, int y, int count, int buttons,
                              int modifiers) {
  if (auto *d = m_document.get())
    d->pClass->postMouseEvent(d, type, x, y, count, buttons, modifiers);
}
void LibreOfficeEngine::composition(int type, const QString &text) {
  if (auto *d = m_document.get();
      d && LIBREOFFICEKIT_DOCUMENT_HAS(d, postWindowExtTextInputEvent))
    d->pClass->postWindowExtTextInputEvent(d, 0, type,
                                           text.toUtf8().constData());
}
void LibreOfficeEngine::paste(const QByteArray &bytes, const QByteArray &mime) {
  if (auto *d = m_document.get())
    d->pClass->paste(d, mime.constData(), bytes.constData(), bytes.size());
}
void LibreOfficeEngine::selection() {
  if (auto *d = m_document.get()) {
    char *text =
        d->pClass->getTextSelection(d, "text/plain;charset=utf-8", nullptr);
    emit selectionReady(m_epoch, QString::fromUtf8(text ? text : ""));
    free(text);
  }
}
void LibreOfficeEngine::copy(bool cut) {
  if (auto *d = m_document.get()) {
    char *plain =
        d->pClass->getTextSelection(d, "text/plain;charset=utf-8", nullptr);
    char *html = d->pClass->getTextSelection(d, "text/html", nullptr);
    emit clipboardReady(m_epoch, QByteArray(plain ? plain : ""),
                        QByteArray(html ? html : ""));
    free(plain);
    free(html);
    if (cut)
      command(".uno:Cut", {});
  }
}
void LibreOfficeEngine::save(const QString &path) {
  if (auto *d = m_document.get())
    emit saved(
        m_epoch,
        d->pClass->saveAs(d, QUrl::fromLocalFile(path).toEncoded().constData(),
                          "odt", nullptr));
}
void LibreOfficeEngine::viewport(QRect area, QSize pixels, QSize twips) {
  if (auto *d = m_document.get()) {
    d->pClass->setClientZoom(d, pixels.width(), pixels.height(), twips.width(),
                             twips.height());
    d->pClass->setClientVisibleArea(d, area.x(), area.y(), area.width(),
                                    area.height());
  }
}
} // namespace lm
