#pragma once
#include "document/DocumentSession.h"
#include <QAbstractListModel>
#include <QKeyEvent>
namespace lm {
class Command : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString id MEMBER id CONSTANT)
  Q_PROPERTY(QString label MEMBER label CONSTANT)
  Q_PROPERTY(QString icon MEMBER icon CONSTANT)
  Q_PROPERTY(QString uno MEMBER uno CONSTANT)
  Q_PROPERTY(QString shortcut MEMBER shortcut CONSTANT)
  Q_PROPERTY(QString category MEMBER category CONSTANT)
  Q_PROPERTY(QString context MEMBER context CONSTANT)
  Q_PROPERTY(QString argumentsMetadata MEMBER argumentsMetadata CONSTANT)
  Q_PROPERTY(bool checkable MEMBER checkable CONSTANT)
  Q_PROPERTY(bool requiresValue MEMBER requiresValue CONSTANT)
  Q_PROPERTY(bool enabled MEMBER enabled NOTIFY stateChanged)
  Q_PROPERTY(bool checked MEMBER checked NOTIFY stateChanged)
  Q_PROPERTY(QString value MEMBER value NOTIFY stateChanged)
  Q_PROPERTY(bool stateObserved MEMBER stateObserved NOTIFY stateChanged)
  Q_PROPERTY(bool indeterminate MEMBER indeterminate NOTIFY stateChanged)
public:
  using QObject::QObject;
  QString id, label, icon, uno, shortcut, category, context, argumentsMetadata,
      value;
  QByteArray arguments;
  bool enabled = false, checked = false, checkable = false;
  bool requiresValue = false, stateObserved = false, indeterminate = false;
signals:
  void stateChanged();
};
class CommandRegistry : public QAbstractListModel {
  Q_OBJECT
public:
  enum Role { CommandRole = Qt::UserRole + 1 };
  explicit CommandRegistry(DocumentSession *session, QObject *parent = nullptr);
  int rowCount(const QModelIndex & = {}) const override {
    return m_commands.size();
  }
  QVariant data(const QModelIndex &i, int role) const override;
  QHash<int, QByteArray> roleNames() const override {
    return {{CommandRole, "command"}};
  }
  Q_INVOKABLE lm::Command *get(const QString &id) const;
  Q_INVOKABLE QStringList pasteSpecialFormats() const;
  Q_INVOKABLE bool trigger(const QString &id);
  Q_INVOKABLE bool setValue(const QString &id, const QString &value);
  bool dispatchKey(QKeyEvent *event);
  bool addShortcut(const QString &id, const QString &sequence);
  int shortcutCount() const { return m_shortcuts.size(); }
  void addSyntheticCommands(int count);
signals:
  void triggered(QString id);
  void saveAsRequested();
  void saveCopyRequested();
  void exportPdfRequested();
  void exportPdfOptionsRequested();
  void exportEpubRequested();
  void exportRequested();
  void pasteSpecialRequested();
  void insertImageRequested();
  void replaceImageRequested();
  void insertDocumentRequested();
  void insertTableRequested();
  void splitTableCellRequested();
  void splitTableRequested();
  void tablePropertiesRequested();
  void convertTextToTableRequested();
  void convertTableToTextRequested();
  void sortRequested(QString mode);
  void wordCountRequested();
  void spellingRequested();
  void thesaurusRequested();
  void documentPropertiesRequested();
  void paragraphDialogRequested();
  void pageColumnsDialogRequested();
  void characterDialogRequested();
  void createParagraphStyleRequested();
  void insertBookmarkRequested();
  void insertSectionRequested();
  void editSectionsRequested();
  void insertHyperlinkRequested();
  void insertReferenceRequested();
  void insertSpecialCharacterRequested();
  void insertTableOfContentsRequested();
  void insertIndexEntryRequested();
  void insertTableCaptionRequested();
  void editTableOfContentsRequested();
  void insertCommentRequested();
  void goToPageRequested();
  void findRequested();
  void findReplaceRequested();
  void shortcutConflict(QString existing, QString rejected);

private:
  void execute(Command *command);
  void state(const QString &uno, const QString &value);
  void refreshValueAvailability();
  bool m_lastReady = false;
  bool m_lastReadOnly = false;
  DocumentSession *m_session;
  QList<Command *> m_commands;
  QHash<QString, Command *> m_ids;
  QHash<int, QString> m_shortcuts;
  QHash<int, QString> m_applicationShortcuts;
  QSet<QString> m_nativeParagraphNames;
};
} // namespace lm
Q_DECLARE_METATYPE(lm::Command *)
