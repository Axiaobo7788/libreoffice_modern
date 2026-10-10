import 'package:flutter/gestures.dart';
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../../service/writer/document_state.dart';
import '../../service/writer/render.dart';

/// Writer 主视图的滚动/缩放区域，抽离便于维护。
class WriterScrollArea extends StatefulWidget {
  final DocumentState state;
  final WriterRenderer renderer;

  const WriterScrollArea({
    super.key,
    required this.state,
    required this.renderer,
  });

  @override
  State<WriterScrollArea> createState() => _WriterScrollAreaState();
}

class _WriterScrollAreaState extends State<WriterScrollArea> {
  final ScrollController _vScroll = ScrollController();
  final ScrollController _hScroll = ScrollController();

  double? _scaleStartZoom;
  double? _viewZoomOverride;
  bool _initialRenderScheduled = false;

  // 防止 Ctrl+滚轮同时走 PointerScroll + ScrollNotification 两条路径导致缩放两次。
  bool _skipNextCtrlScrollNotification = false;

  bool _isCtrlPressed() {
    final keys = HardwareKeyboard.instance.logicalKeysPressed;
    return keys.contains(LogicalKeyboardKey.controlLeft) ||
        keys.contains(LogicalKeyboardKey.controlRight);
  }

  void _handleCtrlZoomDelta(DocumentState ds, double dy) {
    if (dy == 0) return;
    if (dy > 0) {
      ds.zoomOut();
    } else {
      ds.zoomIn();
    }
  }

  void _handlePointerScroll(PointerSignalEvent signal) {
    if (signal is! PointerScrollEvent) return;

    // 捏合缩放进行中，不处理 Ctrl 滚轮，避免手势竞争。
    if (_viewZoomOverride != null) return;
    if (!_isCtrlPressed()) return;

    _skipNextCtrlScrollNotification = true;
    WidgetsBinding.instance.addPostFrameCallback((_) {
      _skipNextCtrlScrollNotification = false;
    });

    _handleCtrlZoomDelta(widget.state, signal.scrollDelta.dy);
  }

  void _scheduleInitialRenderIfNeeded(
    double basePageWidth,
    double devicePixelRatio,
  ) {
    final ds = widget.state;
    if (ds.pagesCount != 0 || ds.docPath == null) {
      _initialRenderScheduled = false;
      return;
    }
    if (_initialRenderScheduled) return;
    _initialRenderScheduled = true;
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (!mounted) return;
      if (ds.pagesCount == 0 && ds.docPath != null) {
        () async {
          try {
            await widget.renderer.renderPage(
              path: ds.docPath!,
              viewportWidth: basePageWidth,
              devicePixelRatio: devicePixelRatio,
              state: ds,
              pageIndex: 0,
            );
          } catch (e, st) {
            debugPrint('initial render error: $e\n$st');
          }
        }();
      }
      _initialRenderScheduled = false;
    });
  }

  @override
  Widget build(BuildContext context) {
    final ds = widget.state;

    return Listener(
      behavior: HitTestBehavior.translucent,
      onPointerSignal: _handlePointerScroll,
      child: LayoutBuilder(
        builder: (context, constraints) {
          final basePageWidth = constraints.maxWidth * 0.9;
          final devicePixelRatio = MediaQuery.of(context).devicePixelRatio;

          // 布局直接跟随当前视图缩放（手势中也是如此），避免 Transform 叠加造成跳动。
          final viewZoom = _viewZoomOverride ?? ds.zoom;
          final layoutZoom = viewZoom;

          _scheduleInitialRenderIfNeeded(basePageWidth, devicePixelRatio);

          if (ds.docPath == null) {
            return const Center(child: Text('Please open a document'));
          }
          if (ds.pagesCount == 0) {
            return const Center(child: CircularProgressIndicator());
          }

          // 始终保持外层结构一致；当 zoom<1 时不缩小容器，避免边框/滚动条跟着内容缩放。
          final enableHScroll = layoutZoom > 1.001;
          final contentWidth = enableHScroll
              ? (constraints.maxWidth * layoutZoom)
              : constraints.maxWidth;

          Widget list = ListView.builder(
            controller: _vScroll,
            itemCount: ds.pagesCount,
            padding: const EdgeInsets.symmetric(vertical: 20),
            itemBuilder: (context, index) {
              return _PageItem(
                pageIndex: index,
                filePath: ds.docPath!,
                viewportWidth: basePageWidth,
                devicePixelRatio: devicePixelRatio,
                viewZoom: viewZoom,
                state: ds,
                renderer: widget.renderer,
              );
            },
          );

          // 垂直滚动条始终可见
          list = Scrollbar(
            controller: _vScroll,
            thumbVisibility: true,
            child: list,
          );

          // Ctrl+滚轮兜底：当 PointerScrollEvent 被 Scrollable 吞掉时，用 ScrollUpdateNotification 的 delta 来缩放。
          list = NotificationListener<ScrollNotification>(
            onNotification: (notification) {
              if (_viewZoomOverride != null) return false; // pinch中不参与
              if (_skipNextCtrlScrollNotification) return false;
              if (!_isCtrlPressed()) return false;
              if (notification is! ScrollUpdateNotification) return false;

              final dy = notification.scrollDelta;
              if (dy == null || dy == 0) return false;

              final p = notification.metrics.pixels;
              if (p < notification.metrics.minScrollExtent ||
                  p > notification.metrics.maxScrollExtent) {
                return false;
              }

              _handleCtrlZoomDelta(ds, dy);
              return true; // consume: prevent scroll movement while zooming
            },
            child: list,
          );

          // 触控板/触控捏合缩放：手势中仅视觉缩放，松手提交 zoom 触发高清重渲。
          list = GestureDetector(
            onScaleStart: (_) {
              _scaleStartZoom = ds.zoom;
              _viewZoomOverride = ds.zoom;
              setState(() {});
            },
            onScaleUpdate: (details) {
              if (_scaleStartZoom == null) return;
              _viewZoomOverride = (_scaleStartZoom! * details.scale).clamp(
                0.1,
                4.0,
              );

              setState(() {});
            },
            onScaleEnd: (_) {
              final commit = _viewZoomOverride;
              _scaleStartZoom = null;
              _viewZoomOverride = null;
              setState(() {});
              if (commit != null) {
                ds.setZoom(commit);
              }
            },
            child: list,
          );

          return Scrollbar(
            controller: _hScroll,
            thumbVisibility: true,
            child: SingleChildScrollView(
              controller: _hScroll,
              scrollDirection: Axis.horizontal,
              physics: enableHScroll
                  ? const ClampingScrollPhysics()
                  : const NeverScrollableScrollPhysics(),
              child: SizedBox(width: contentWidth, child: list),
            ),
          );
        },
      ),
    );
  }
}

/// 单页组件：负责显示或请求渲染自己这一页
class _PageItem extends StatefulWidget {
  final int pageIndex;
  final String filePath;
  final double viewportWidth;
  final double devicePixelRatio;
  final double viewZoom;
  final DocumentState state;
  final WriterRenderer renderer;

  const _PageItem({
    required this.pageIndex,
    required this.filePath,
    required this.viewportWidth,
    required this.devicePixelRatio,
    required this.viewZoom,
    required this.state,
    required this.renderer,
  });

  @override
  State<_PageItem> createState() => _PageItemState();
}

class _PageItemState extends State<_PageItem> {
  bool _isLoading = false;

  @override
  void initState() {
    super.initState();
    _checkAndLoad();
  }

  @override
  void didUpdateWidget(covariant _PageItem oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.viewportWidth != widget.viewportWidth ||
        oldWidget.viewZoom != widget.viewZoom ||
        widget.state.getPageStamp(widget.pageIndex) !=
            widget.state.renderStamp) {
      _checkAndLoad();
    }
  }

  void _checkAndLoad() {
    final cached = widget.state.getPageImage(widget.pageIndex);
    final cachedStamp = widget.state.getPageStamp(widget.pageIndex);
    final currentStamp = widget.state.renderStamp;
    final isFresh = cached != null && cachedStamp == currentStamp;

    if (isFresh || _isLoading) return;

    _isLoading = true;
    WidgetsBinding.instance.addPostFrameCallback((_) async {
      if (!mounted) {
        _isLoading = false;
        return;
      }

      final cached2 = widget.state.getPageImage(widget.pageIndex);
      final stamp2 = widget.state.getPageStamp(widget.pageIndex);
      final current2 = widget.state.renderStamp;
      final fresh2 = cached2 != null && stamp2 == current2;
      if (fresh2) {
        _isLoading = false;
        return;
      }

      try {
        await widget.renderer.renderPage(
          path: widget.filePath,
          viewportWidth: widget.viewportWidth,
          devicePixelRatio: widget.devicePixelRatio,
          state: widget.state,
          pageIndex: widget.pageIndex,
        );
      } catch (e) {
        debugPrint('render page ${widget.pageIndex} error: $e');
      } finally {
        if (!mounted) return;
        setState(() {
          _isLoading = false;
        });
      }
    });
  }

  @override
  Widget build(BuildContext context) {
    final image = widget.state.getPageImage(widget.pageIndex);
    final baseWidth = widget.viewportWidth;

    // 布局直接使用当前视图缩放（手势中的 viewZoom），避免 Transform 叠加导致跳动。
    final layoutWidth = (baseWidth * widget.viewZoom).clamp(200.0, 8192.0);

    double layoutHeight;
    if (image != null) {
      final ratio = image.height / image.width;
      layoutHeight = (layoutWidth * ratio).clamp(200.0, 16384.0);
    } else {
      final twips = widget.state.docSizeTwips;
      final aspect = (twips.wTwips > 0 && twips.hTwips > 0)
          ? (twips.hTwips / twips.wTwips)
          : 1.414;
      layoutHeight = (layoutWidth * aspect).clamp(200.0, 16384.0);
    }

    Widget content;
    if (image == null) {
      content = Container(
        width: layoutWidth,
        height: layoutHeight,
        color: Colors.white,
        child: const Center(child: CircularProgressIndicator()),
      );
    } else {
      content = Container(
        decoration: BoxDecoration(
          boxShadow: [
            BoxShadow(
              color: Colors.black.withValues(alpha: 0.1),
              blurRadius: 5,
              offset: const Offset(0, 2),
            ),
          ],
        ),
        child: SizedBox(
          width: layoutWidth,
          height: layoutHeight,
          child: RawImage(image: image, fit: BoxFit.contain),
        ),
      );
    }

    return Padding(
      padding: const EdgeInsets.only(bottom: 10),
      child: Center(child: content),
    );
  }
}
