#pragma once

#include <QString>

namespace lm::test {

struct GuiIsolationProof {
  bool valid = false;
  QString error;
  QString ownedRoot;
  QString runId;
  qint64 busPid = -1;
  qint64 compositorPid = -1;
  qint64 fcitxPid = -1;
};

// Validate the executable ownership boundary for a native GUI/Fcitx test.
// The caller must fail closed before making a mutating D-Bus call when this
// proof is invalid.
GuiIsolationProof verifyGuiTestIsolation();

// Exposed for cheap negative safety tests. This never connects to D-Bus.
bool processMatchesIsolation(qint64 pid, const QString &expectedExecutable,
                             quint64 expectedStartTicks,
                             const QString &requiredEnvironmentKey,
                             const QString &requiredEnvironmentValue,
                             QString *error);

} // namespace lm::test
