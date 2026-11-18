#pragma once

#include <QByteArray>

namespace lm {

enum class OdtImportSafety { Safe, PageHeaderOrFooter, Unverified };

// Check the same immutable bytes that the worker will give to Writer.
OdtImportSafety inspectOdtForInsertion(const QByteArray &package);

} // namespace lm
