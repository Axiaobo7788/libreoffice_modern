#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

namespace lm {

struct HorizontalRulerTabState {
  int positionMm100 = 0;
  int style = 0;
};

struct HorizontalRulerState {
  bool valid = false;
  int margin1Mm100 = 0;
  int margin2Mm100 = 0;
  int leftOffsetMm100 = 0;
  int pageOffsetMm100 = 0;
  int pageWidthMm100 = 0;
  QString unit;
  QList<HorizontalRulerTabState> tabs;

  void reset();
  static bool parse(const QByteArray &payload, HorizontalRulerState *state,
                    QString *error = nullptr);
};

} // namespace lm
