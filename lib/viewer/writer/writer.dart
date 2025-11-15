import 'dart:ui' as ui;
import 'package:flutter/material.dart';
import 'package:provider/provider.dart';

import '../../service/writer/document_state.dart';
import '../../service/writer/component_command.dart';
import '../../service/writer/render.dart';
import '../../component/classic_toolbar.dart';
import '../../component/module.dart';

/// Writer main page skeleton: toolbar (light), content placeholder, status bar.
/// No file I/O or rendering here; only state transitions and layout.
class WriterPage extends StatefulWidget {
  const WriterPage({super.key});

  @override
  State<WriterPage> createState() => _WriterPageState();
}

class _WriterPageState extends State<WriterPage> {
  // Handlers receive inner BuildContext that can see Provider.
  void _onOpen(BuildContext ctx) {
    debugPrint('[WRITER] Open document clicked');
    ctx.read<DocumentState>().setDocumentPath('/path/to/document.odt');
  }

  void _onZoomIn(BuildContext ctx) {
    final ds = ctx.read<DocumentState>();
    ds.setZoom(ds.zoom * 1.1);
  }

  void _onZoomOut(BuildContext ctx) {
    final ds = ctx.read<DocumentState>();
    ds.setZoom(ds.zoom / 1.1);
  }

  void _onFitWidth(BuildContext ctx) {
    final ds = ctx.read<DocumentState>();
    ds.setZoom(1.0);
  }

  void _onPrevPage(BuildContext ctx) {
    final ds = ctx.read<DocumentState>();
    ds.setPage(ds.currentPage - 1);
  }

  void _onNextPage(BuildContext ctx) {
    final ds = ctx.read<DocumentState>();
    ds.setPage(ds.currentPage + 1);
  }

  @override
  Widget build(BuildContext context) {
    return ChangeNotifierProvider(
      create: (_) => DocumentState(),
      child: Consumer<DocumentState>(
        builder: (context, ds, _) {
          final categories = WriterMenuSchema.build();
          final registry = WriterCommandRegistry();
          return Scaffold(
            appBar: ClassicToolbar(
              categories: categories,
              onAction: (a) => registry.execute(context, a),
            ),
            body: Column(
              children: [
                // Page navigation row
                Padding(
                  padding: const EdgeInsets.symmetric(
                    horizontal: 12,
                    vertical: 8,
                  ),
                  child: Row(
                    children: [
                      IconButton(
                        onPressed: (ds.currentPage > 0)
                            ? () => _onPrevPage(context)
                            : null,
                        icon: const Icon(Icons.chevron_left),
                        tooltip: 'Previous page',
                      ),
                      Text('Page ${ds.currentPage + 1} / ${ds.totalPages}'),
                      IconButton(
                        onPressed: (ds.currentPage + 1 < ds.totalPages)
                            ? () => _onNextPage(context)
                            : null,
                        icon: const Icon(Icons.chevron_right),
                        tooltip: 'Next page',
                      ),
                      const Spacer(),
                      if (ds.docPath != null)
                        Text(
                          ds.docPath!,
                          overflow: TextOverflow.ellipsis,
                          style: const TextStyle(fontStyle: FontStyle.italic),
                        ),
                    ],
                  ),
                ),
                const Divider(height: 1),
                // Content: actual document canvas
                const Expanded(child: WriterCanvas()),
                // Status bar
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
                      if (ds.hasError) ...[
                        const SizedBox(width: 12),
                        Text(
                          ds.error!,
                          style: const TextStyle(color: Colors.red),
                          overflow: TextOverflow.ellipsis,
                        ),
                      ],
                      const Spacer(),
                      Text('TileMode=${ds.tileMode}'),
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

/// Canvas that renders first page of current document.
/// Reacts to docPath / zoom changes and viewport width.
class WriterCanvas extends StatefulWidget {
  const WriterCanvas({super.key});

  @override
  State<WriterCanvas> createState() => _WriterCanvasState();
}

class _WriterCanvasState extends State<WriterCanvas> {
  final WriterRenderer _renderer = WriterRenderer();
  ui.Image? _image;
  String? _lastPath;
  double _lastZoom = 1.0;
  int _lastPage = 0;
  bool _isRendering = false;

  // 记录当前布局宽度，给触发渲染用
  double _lastViewportWidth = 0;

  @override
  Widget build(BuildContext context) {
    return LayoutBuilder(
      builder: (ctx, constraints) {
        final ds = context.watch<DocumentState>();
        final viewportWidth = constraints.maxWidth;
        _lastViewportWidth = viewportWidth;

        if (_shouldRerender(ds, viewportWidth)) {
          // 不在 build 里直接调用渲染，而是延后到这一帧结束
          WidgetsBinding.instance.addPostFrameCallback((_) {
            // 再检查一次，避免重复排队
            final dsNow = context.read<DocumentState>();
            if (mounted &&
                !_isRendering &&
                _shouldRerender(dsNow, _lastViewportWidth)) {
              _triggerRender(_lastViewportWidth);
            }
          });
        }

        if (_image == null) {
          return const Center(child: CircularProgressIndicator());
        }

        return FittedBox(
          alignment: Alignment.topCenter,
          child: SizedBox(
            width: _image!.width.toDouble(),
            height: _image!.height.toDouble(),
            child: CustomPaint(painter: _ImagePainter(_image!)),
          ),
        );
      },
    );
  }

  bool _shouldRerender(DocumentState ds, double viewportWidth) {
    if (viewportWidth <= 0) return false;
    if (ds.docPath == null || ds.docPath!.isEmpty) return false;
    if (_image == null) return true;
    if (ds.docPath != _lastPath) return true;
    if (ds.zoom != _lastZoom) return true;
    if (ds.currentPage != _lastPage) return true;
    return false;
  }

  Future<void> _triggerRender(double viewportWidth) async {
    final ds = context.read<DocumentState>();
    final path = ds.docPath;
    if (path == null || path.isEmpty) return;
    if (_isRendering) return;

    _isRendering = true;
    try {
      final img = await _renderer.renderPage(
        path: path,
        viewportWidth: viewportWidth,
        state: ds,
      );
      if (!mounted) return;

      setState(() {
        _image = img;
        _lastPath = path;
        _lastZoom = ds.zoom;
        _lastPage = ds.currentPage;
        _isRendering = false;
      });
    } catch (e) {
      debugPrint('WriterCanvas render error: $e');
      if (!mounted) return;
      setState(() {
        _isRendering = false;
      });
    }
  }
}

class _ImagePainter extends CustomPainter {
  final ui.Image image;
  _ImagePainter(this.image);

  @override
  void paint(Canvas canvas, Size size) {
    final paint = Paint();
    canvas.drawImage(image, Offset.zero, paint);
  }

  @override
  bool shouldRepaint(_ImagePainter oldDelegate) => oldDelegate.image != image;
}
