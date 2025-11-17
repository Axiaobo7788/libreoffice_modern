import 'dart:async';
import 'dart:typed_data';
import 'dart:ui' as ui;
import 'package:flutter/foundation.dart';

import '../../lok/api.dart';
import 'document_state.dart';

/// 负责调用 LibreOfficeKit 渲染 Writer 文档页面。
class WriterRenderer {
  /// 渲染当前页成一张 ui.Image。
  Future<ui.Image> renderPage({
    required String path,
    required double viewportWidth,
    required DocumentState state,
  }) async {
    // 简单的“版本号”防抖，避免旧渲染结果覆盖新结果
    final stamp = state.nextRenderStamp();
    debugPrint(
      '[WriterRenderer] start#$stamp path=$path viewportW=$viewportWidth',
    );

    final doc = LibreOfficeKit.openDocument(path);
    try {
      // 获取总页数和整份文档 twips 尺寸
      final parts = doc.parts;
      final sizeTwips = doc.getSizeTwips();
      state.setPagesCount(parts);
      state.setDocSizeTwips(sizeTwips.wTwips, sizeTwips.hTwips);

      final tileMode = doc.tileMode;
      state.setTileMode(tileMode);

      // 新增：试着打印 AllPageSize JSON
      final json = doc.getCommandValues('.uno:AllPageSize');
      debugPrint('[WriterRenderer] AllPageSize: $json');

      final wTwips = sizeTwips.wTwips.toDouble().clamp(1, 1e9);
      final hTwipsTotal = sizeTwips.hTwips.toDouble().clamp(1, 1e12);
      final pages = parts > 0 ? parts : 1;

      // 目前还没有每页真实高度，只能用平均值
      final hPageTwips = (hTwipsTotal / pages).clamp(1.0, hTwipsTotal);

      // 当前页索引（0-based）
      final pageIndex = state.currentPage.clamp(0, pages - 1);
      final tilePosYTwips = (hPageTwips * pageIndex).toInt();

      // ---- 根据 twips 比例推算 canvas 像素大小 ----
      // 以视图宽度为基准，让页面宽度铺满视图（再乘 zoom）
      final desiredPagePxW = (viewportWidth * state.zoom).clamp(200.0, 4096.0);
      final scale = desiredPagePxW / wTwips; // pixels / twip
      final canvasPxW = desiredPagePxW.round();
      final canvasPxH = (hPageTwips * scale).round().clamp(200, 8192);

      debugPrint(
        '[WriterRenderer]#$stamp pages=$pages current=$pageIndex '
        'docTwips=${wTwips.toInt()}x${hTwipsTotal.toInt()} '
        'pageTwipsH=${hPageTwips.toInt()} '
        'canvas=${canvasPxW}x$canvasPxH scale=$scale',
      );

      final buffer = Uint8List(canvasPxW * canvasPxH * 4);

      // 告知核心当前 zoom / 可见区域（可选，但建议设置，便于后续扩展）
      doc.setClientZoom(
        tilePixelWidth: canvasPxW,
        tilePixelHeight: canvasPxH,
        tileTwipWidth: wTwips.toInt(),
        tileTwipHeight: hPageTwips.toInt(),
      );
      doc.setClientVisibleArea(
        x: 0,
        y: tilePosYTwips,
        width: wTwips.toInt(),
        height: hPageTwips.toInt(),
      );

      // 直接让 LOK 渲染当前页的 twips 区域到整个 canvas
      doc.paintTile(
        buffer: buffer,
        canvasWidth: canvasPxW,
        canvasHeight: canvasPxH,
        tilePosX: 0,
        tilePosY: tilePosYTwips,
        tileWidth: wTwips.toInt(),
        tileHeight: hPageTwips.toInt(),
      );

      // TileMode: 0=RGBA,1=BGRA。ui 只需要我们告诉是哪种格式即可。
      final pf = (tileMode == 1)
          ? ui.PixelFormat.bgra8888
          : ui.PixelFormat.rgba8888;

      // 填充 alpha = 255，避免透明问题
      for (int i = 0; i < buffer.length; i += 4) {
        buffer[i + 3] = 0xFF;
      }

      // 转成 ui.Image
      final completer = Completer<ui.Image>();
      ui.decodeImageFromPixels(
        buffer,
        canvasPxW,
        canvasPxH,
        pf,
        (img) => completer.complete(img),
        rowBytes: canvasPxW * 4,
      );
      final img = await completer.future;

      // 如果在渲染期间又触发了新的渲染请求，就丢掉这个旧结果
      if (state.renderStamp != stamp) {
        debugPrint(
          '[WriterRenderer]#$stamp outdated (current=${state.renderStamp}), drop image',
        );
      }

      return img;
    } catch (e, st) {
      debugPrint('[WriterRenderer] error: $e\n$st');
      state.setError('$e');
      rethrow;
    } finally {
      doc.close();
    }
  }
}
