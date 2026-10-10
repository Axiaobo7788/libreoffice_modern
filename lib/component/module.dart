import 'package:flutter/material.dart';

/// Base node for classic menu tree.
abstract class MenuNode {
  const MenuNode();
}

/// A separator line inside a submenu.
class MenuSeparator extends MenuNode {
  const MenuSeparator();
}

/// A clickable menu action (will map to UNO or internal command).
class MenuAction extends MenuNode {
  final String id; // internal command id (e.g. file.open)
  final String label; // visible text
  final IconData? icon; // optional icon (toolbar / quick access)
  final String? unoCommand; // UNO command string (e.g. .uno:Bold)
  final Map<String, dynamic>? unoArgs;
  final bool enabled; // initial enable state
  final bool checkable; // for toggle actions
  final bool checked; // initial checked state

  const MenuAction({
    required this.id,
    required this.label,
    this.icon,
    this.unoCommand,
    this.unoArgs,
    this.enabled = true,
    this.checkable = false,
    this.checked = false,
  });
}

/// A top-level menu category (File / Edit / View ...) holding submenu nodes.
class MenuCategory {
  final String id;
  final String label;
  final List<MenuNode> children;
  const MenuCategory({
    required this.id,
    required this.label,
    required this.children,
  });
}

/// Writer classic menu schema builder.
/// 后续 Calc / Impress 只需提供各自的 buildXxxMenu()。
class WriterMenuSchema {
  static List<MenuCategory> build() {
    return [
      MenuCategory(
        id: 'file',
        label: 'File',
        children: const [
          MenuAction(id: 'file.new', label: 'New'),
          MenuAction(id: 'file.open', label: 'Open', icon: Icons.folder_open),
          MenuAction(id: 'file.save', label: 'Save', icon: Icons.save),
          MenuAction(id: 'file.saveAs', label: 'Save As'),
          MenuAction(id: 'file.exportPdf', label: 'Export PDF'),
          const MenuSeparator(),
          MenuAction(id: 'file.close', label: 'Close'),
          MenuAction(id: 'file.exit', label: 'Exit'),
        ],
      ),
      MenuCategory(
        id: 'edit',
        label: 'Edit',
        children: const [
          MenuAction(id: 'edit.undo', label: 'Undo', icon: Icons.undo),
          MenuAction(id: 'edit.redo', label: 'Redo', icon: Icons.redo),
          const MenuSeparator(),
          MenuAction(id: 'edit.cut', label: 'Cut', icon: Icons.content_cut),
          MenuAction(id: 'edit.copy', label: 'Copy', icon: Icons.copy),
          MenuAction(id: 'edit.paste', label: 'Paste', icon: Icons.paste),
          const MenuSeparator(),
          MenuAction(id: 'edit.selectAll', label: 'Select All'),
        ],
      ),
      MenuCategory(
        id: 'view',
        label: 'View',
        children: const [
          MenuAction(id: 'view.zoomIn', label: 'Zoom In', icon: Icons.zoom_in),
          MenuAction(
            id: 'view.zoomOut',
            label: 'Zoom Out',
            icon: Icons.zoom_out,
          ),
          MenuAction(id: 'view.fitWidth', label: 'Fit Width'),
        ],
      ),
      MenuCategory(
        id: 'format',
        label: 'Format',
        children: const [
          MenuAction(
            id: 'format.bold',
            label: 'Bold',
            icon: Icons.format_bold,
            unoCommand: '.uno:Bold',
            checkable: true,
          ),
          MenuAction(
            id: 'format.italic',
            label: 'Italic',
            icon: Icons.format_italic,
            unoCommand: '.uno:Italic',
            checkable: true,
          ),
          MenuAction(
            id: 'format.underline',
            label: 'Underline',
            icon: Icons.format_underline,
            unoCommand: '.uno:Underline',
            checkable: true,
          ),
        ],
      ),
    ];
  }
}

/// Toolbar action for ribbon/quick-access bars.
class ToolbarAction {
  final String id;
  final String label;
  final IconData icon;
  final bool enabled;

  const ToolbarAction({
    required this.id,
    required this.label,
    required this.icon,
    this.enabled = true,
  });
}

/// Simple selection holder (last chosen action id).
class ActionSelection {
  static String? currentId;
  static void select(String id) {
    currentId = id;
    debugPrint('[ACTION] selected: $id');
  }
}

/// Helper to flatten all actions for toolbars / lookup.
class MenuIndex {
  final Map<String, MenuAction> _map = {};

  MenuIndex.fromCategories(List<MenuCategory> cats) {
    for (final c in cats) {
      for (final node in c.children) {
        if (node is MenuAction) {
          _map[node.id] = node;
        }
      }
    }
  }

  MenuAction? get(String id) => _map[id];
  Iterable<MenuAction> all() => _map.values;
}
