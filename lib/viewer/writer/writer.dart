import 'package:flutter/material.dart';
import 'package:provider/provider.dart';

import '../../service/writer/document_state.dart';
import '../../service/writer/component_command.dart';
import '../../service/writer/render.dart';
import '../../component/classic_toolbar.dart';
import '../../component/module.dart';
import 'scoll.dart';

class WriterPage extends StatefulWidget {
  const WriterPage({super.key});

  @override
  State<WriterPage> createState() => _WriterPageState();
}

class _WriterPageState extends State<WriterPage> {
  // 渲染器实例放在 State 里复用
  final WriterRenderer _renderer = WriterRenderer();

  @override
  Widget build(BuildContext context) {
    return ChangeNotifierProvider(
      create: (_) => DocumentState(),
      child: Consumer<DocumentState>(
        builder: (context, ds, _) {
          final categories = WriterMenuSchema.build();
          final registry = WriterCommandRegistry();

          return Scaffold(
            // 1. 保留菜单栏
            appBar: ClassicToolbar(
              categories: categories,
              onAction: (a) => registry.execute(context, a),
            ),
            backgroundColor: Colors.grey[200], // 灰色背景
            body: Column(
              children: [
                // 2. 替换中间内容为可维护的滚动/缩放组件
                Expanded(
                  child: WriterScrollArea(state: ds, renderer: _renderer),
                ),

                // 3. 保留状态栏
                Container(
                  height: 28,
                  decoration: BoxDecoration(
                    border: Border(
                      top: BorderSide(color: Theme.of(context).dividerColor),
                    ),
                    color: Theme.of(context).colorScheme.surface,
                  ),
                  alignment: Alignment.centerLeft,
                  padding: const EdgeInsets.symmetric(horizontal: 12),
                  child: Row(
                    children: [
                      Text(ds.statusText),
                      if (ds.isLoading) ...[
                        const SizedBox(width: 8),
                        const SizedBox(
                          width: 14,
                          height: 14,
                          child: CircularProgressIndicator(strokeWidth: 2),
                        ),
                      ],
                      const Spacer(),
                      Text(ds.zoomLabel),
                      const SizedBox(width: 12),
                      Text('Pages: ${ds.pagesCount}'),
                      const SizedBox(width: 12),
                      Text('Render#${ds.renderStamp}'),
                    ],
                  ),
                ),
              ],
            ),
          );
        },
      ),
    );
  }
}
