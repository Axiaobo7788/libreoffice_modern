#pragma once

namespace lm {
class ModernDocumentView;

// Installs a public Qt accessibility factory and the bounded paragraph node.
// The canvas is a container: its child represents only LOK's focused paragraph.
void installDocumentAccessibility(ModernDocumentView *view);
} // namespace lm
