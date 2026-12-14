// Standalone shape and view checks for the experimental count adapter.
#define LOK_USE_UNSTABLE_API
#include <LibreOfficeKit/LibreOfficeKit.h>
#include "KitWordCount.h"
#include <QJsonArray>
#include <cassert>

#ifdef NDEBUG
#error Keep the count adapter checks enabled
#endif

int main() {
    const QJsonObject counts{{"words", 3}, {"characters", 9}, {"charactersNoSpaces", 7},
                             {"asianWords", 2}};
    const QJsonObject doc{{"words", 5}, {"characters", 17}, {"charactersNoSpaces", 15},
                          {"asianWords", 2}};
    const QJsonObject reply{{"viewId", 3}, {"document", doc}, {"selection", counts},
                            {"comments", 1}};
    const auto data = lm::kitCountData(reply, 3);
    assert(data.size() == 23 && data.value("documentWords") == "5");
    assert(data.value("selectionCharactersNoSpaces") == "7");
    assert(data.value("cjkVisible").toBool() && data.value("comments") == "1");
    assert(!data.value("standardizedPagesVisible").toBool());
    assert(lm::kitCountData(reply, 4).isEmpty());
    assert(lm::kitCountData(reply, -1).isEmpty());
    for (const auto &field : reply.keys()) {
        auto incomplete = reply;
        incomplete.remove(field);
        assert(lm::kitCountData(incomplete, 3).isEmpty());
    }
    for (const auto &scope : {"selection", "document"}) {
        for (QJsonValue bad : QJsonArray{true, "2", -1, 2.5, 4294967296LL, 100}) {
            auto wrong = reply;
            auto values = wrong.value(scope).toObject();
            values.insert("charactersNoSpaces", bad);
            wrong.insert(scope, values);
            assert(lm::kitCountData(wrong, 3).isEmpty());
        }
    }
    auto bad = reply;
    bad.insert("comments", "1");
    assert(lm::kitCountData(bad, 3).isEmpty());
}
