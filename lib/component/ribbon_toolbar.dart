import 'package:flutter/material.dart';
import 'module.dart';

typedef ActionHandler = void Function(ToolbarAction action);

class ClassicToolbar extends StatelessWidget implements PreferredSizeWidget {
  final List<ToolbarAction> actions;
  final ActionHandler? onAction;

  const ClassicToolbar({super.key, required this.actions, this.onAction});

  @override
  Size get preferredSize => const Size.fromHeight(56);

  @override
  Widget build(BuildContext context) {
    // Simple horizontal scrollable toolbar with labeled icons.
    return Material(
      elevation: 1,
      color: Theme.of(context).colorScheme.surface,
      child: SizedBox(
        height: preferredSize.height,
        child: ListView.separated(
          padding: const EdgeInsets.symmetric(horizontal: 8),
          scrollDirection: Axis.horizontal,
          itemBuilder: (ctx, i) {
            final a = actions[i];
            return InkWell(
              onTap: a.enabled ? () => onAction?.call(a) : null,
              child: Padding(
                padding: const EdgeInsets.symmetric(horizontal: 8),
                child: Row(
                  children: [
                    Icon(
                      a.icon,
                      size: 20,
                      color: a.enabled ? null : Colors.grey,
                    ),
                    const SizedBox(width: 6),
                    Text(
                      a.label,
                      style: TextStyle(color: a.enabled ? null : Colors.grey),
                    ),
                  ],
                ),
              ),
            );
          },
          separatorBuilder: (_, __) => const VerticalDivider(width: 12),
          itemCount: actions.length,
        ),
      ),
    );
  }
}
