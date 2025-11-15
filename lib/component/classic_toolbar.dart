import 'package:flutter/material.dart';
import 'module.dart';

typedef MenuActionHandler = void Function(MenuAction action);

/// Classic 菜单栏：支持顶级分类(File/Edit/...) + 二级子菜单项。
/// 使用 Material3 MenuBar + SubmenuButton，子项支持分隔线与禁用/可选状态。
class ClassicToolbar extends StatelessWidget implements PreferredSizeWidget {
  /// 顶级菜单分类（如 WriterMenuSchema.build() 输出）
  final List<MenuCategory> categories;

  /// 点击子菜单项回调
  final MenuActionHandler? onAction;

  const ClassicToolbar({super.key, required this.categories, this.onAction});

  @override
  Size get preferredSize => const Size.fromHeight(28);

  @override
  Widget build(BuildContext context) {
    return Material(
      elevation: 1,
      color: Theme.of(context).colorScheme.surface,
      child: SizedBox(
        height: preferredSize.height,
        child: MenuBar(
          children: [for (final cat in categories) _buildCategory(cat)],
        ),
      ),
    );
  }

  /// 构建顶级分类的 SubmenuButton
  Widget _buildCategory(MenuCategory cat) {
    return SubmenuButton(
      menuChildren: [for (final node in cat.children) _buildChildNode(node)],
      child: Text(cat.label),
    );
  }

  /// 构建二级子节点：动作或分隔线
  Widget _buildChildNode(MenuNode node) {
    if (node is MenuSeparator) {
      return const Divider(height: 1, thickness: 1);
    }
    if (node is MenuAction) {
      return MenuItemButton(
        onPressed: node.enabled
            ? () {
                ActionSelection.select(node.id);
                onAction?.call(node);
              }
            : null,
        leadingIcon: node.icon != null
            ? Icon(
                node.icon,
                size: 18,
                color: node.enabled ? null : Colors.grey,
              )
            : null,
        child: Row(
          mainAxisSize: MainAxisSize.min,
          children: [
            Text(
              node.label,
              style: TextStyle(color: node.enabled ? null : Colors.grey),
            ),
            if (node.checkable) ...[
              const SizedBox(width: 8),
              Icon(
                node.checked ? Icons.check_box : Icons.check_box_outline_blank,
                size: 16,
                color: node.enabled ? null : Colors.grey,
              ),
            ],
          ],
        ),
      );
    }
    return const SizedBox.shrink();
  }
}
