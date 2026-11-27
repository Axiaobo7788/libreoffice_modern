#pragma once
#include <QByteArray>
#include <QString>

namespace lm {
enum class RedlineDecisionAction : int { Accept = 0, Reject = 1, Reinstate = 2 };
inline bool isValidRedlineDecisionAction(int value) {
  return value >= int(RedlineDecisionAction::Accept) &&
      value <= int(RedlineDecisionAction::Reinstate);
}
QString redlineIdentityError(const QString &id);
QByteArray redlineArguments(const QString &argumentName, const QString &id);
} // namespace lm
