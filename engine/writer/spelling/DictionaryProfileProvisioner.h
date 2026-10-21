#pragma once
#include <QString>

namespace lm {
struct RuntimeConfig;

struct DictionaryProvisioningResult {
  bool available = false;
  QString error;
};

class DictionaryProfileProvisioner {
public:
  static DictionaryProvisioningResult provision(const RuntimeConfig &config);
};
} // namespace lm
