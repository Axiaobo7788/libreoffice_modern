// Pure Qt Core validation of the experimental manifest. Never loads Kit.
#include <QString>
#include "KitModelAccess.h"
#include "engine/RuntimeManifest.h"
#include <QFile>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <cstdio>

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    using Manifest = lm::RuntimeManifest;
    QTemporaryDir scratch;
    if (!scratch.isValid()) return 3;
    const QString runtime = QString::fromLocal8Bit(argv[1]);
    if (!Manifest::verify(runtime, false).isEmpty()) return 4;
    auto denied = [&](const char *message) {
        return Manifest::verify(scratch.path(), false).contains(message);
    };
    if (!denied("manifest required")) return 5;
    const auto path = scratch.filePath("manifest.json");
    QFile manifest(path);
    if (!manifest.open(QIODevice::NewOnly | QIODevice::WriteOnly) || manifest.write("{}") != 2)
        return 6;
    manifest.close();
    if (!denied("pin mismatch")) return 7;
    // The original manifest without its files is not sufficient.
    if (!manifest.remove() || !QFile::copy(runtime + "/manifest.json", path)
        || !denied("missing or escapes")) return 8;
    QJsonObject expected{{"ProductName", "LibreOfficeDev"}, {"ProductVersion", "26.8"},
                         {"ProductExtension", ".3.1"}, {"BuildId", ""}};
    auto valid = [](const QJsonObject &o) {
        return Manifest::validateVersion(QJsonDocument(o).toJson()).isEmpty();
    };
    if (!valid(expected)) return 9;
    for (const auto &key : expected.keys()) {
        auto changed = expected;
        changed.remove(key);
        if (valid(changed)) return 10;
        changed[key] = "foreign";
        if (valid(changed)) return 11;
    }
    for (bool load : {false, true}) {
        for (bool model : {false, true}) {
            QJsonObject flags{{"commandName", ".uno:ReadOnly"},
                              {"success", load ? "true" : "false"},
                              {"modelReadOnly", model ? "true" : "false"}};
            if (lm::initialReadOnly(flags) != (load || model)) return 12;
            for (const auto &key : flags.keys()) {
                auto invalid = flags;
                invalid.remove(key);
                if (lm::initialReadOnly(invalid)) return 13;
                for (auto v : {QJsonValue(), QJsonValue(false), QJsonValue("unknown")}) {
                    invalid[key] = v;
                    if (lm::initialReadOnly(invalid)) return 14;
                }
            }
        }
    }
    std::puts("Verified manifest, version, load and model vetoes and malformed replies");
}
