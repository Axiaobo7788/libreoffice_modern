// Staged Kit only. Prove the editor projection is reversible and the
// transform is restricted to the changed fields, independently of Writer.
#include <QString>
#define LOK_USE_UNSTABLE_API
#include <LibreOfficeKit/LibreOfficeKit.h>
#include "KitDocumentProperties.h"
#include <cassert>

#ifdef NDEBUG
#error Keep the properties adapter checks enabled
#endif

int main() {
    const QJsonObject root{{"viewId", 5}, {"Title", "100% 中文"}, {"Subject", ""},
                           {"Description", "A\nB"}, {"Keywords", QJsonArray{"a", "文", "a"}}};
    const auto before = lm::kitPropertyData(root, 5);
    assert(before.size() == 4 && before.value("keywords") == "a, 文, a");
    assert(lm::kitPropertyData(root, 0).isEmpty());
    assert(lm::kitPropertyEdits(before, before).isEmpty());
    for (const auto &key : root.keys()) {
        auto wrong = root;
        wrong.remove(key);
        assert(lm::kitPropertyData(wrong, 5).isEmpty());
        wrong.insert(key, true);
        assert(lm::kitPropertyData(wrong, 5).isEmpty());
    }
    for (const QJsonValue &bad : QJsonArray{false, "x,y", " x", "x ", "", 1}) {
        auto wrong = root;
        wrong.insert("Keywords", QJsonArray{bad});
        assert(lm::kitPropertyData(wrong, 5).isEmpty());
    }

    const auto transform = [&](const QVariantMap &after) {
        const auto args = QJsonDocument::fromJson(lm::kitPropertyEdits(before, after)).object();
        assert(args.size() == 2 && args["SynchronMode"].toObject()["value"].toBool());
        const auto payload = args["DataJson"].toObject()["value"].toString().toLatin1();
        const auto json = QJsonDocument::fromJson(QByteArray::fromPercentEncoding(payload));
        const auto group = json.object()["Transforms"].toObject();
        assert(group.keys() == QStringList{"DocumentProperties"});
        return group["DocumentProperties"].toObject();
    };
    auto edited = before;
    edited["title"] = QStringLiteral("Test %32 & \"文\" 😀");
    const QJsonObject titleOnly{{"Title", edited["title"].toString()}};
    assert(transform(edited) == titleOnly);
    edited["keywords"] = QString();
    const QJsonObject cleared{{"Title", edited["title"].toString()}, {"Keywords", QJsonArray{}}};
    assert(transform(edited) == cleared);
    for (const auto *bad : {"one,two", "one, ", " one", "one,  two"}) {
        edited["keywords"] = bad;
        assert(lm::kitPropertyEdits(before, edited).isEmpty());
    }
    for (const auto &bad : {QString(8193, 'a'), QString("X\nY"), QString(1, QChar(1)),
                            QString(1, QChar(0xd800))}) {
        edited = before;
        edited["title"] = bad;
        assert(lm::kitPropertyEdits(before, edited).isEmpty());
    }
}
