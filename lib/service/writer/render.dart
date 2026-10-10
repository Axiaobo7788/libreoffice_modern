import 'dart:async';
import 'dart:typed_data';
import 'dart:ui' as ui;
import 'package:flutter/foundation.dart';

import '../../lok/api.dart';
import 'document_state.dart';

class WriterRenderer {
  // 修改方法签名，增加 pageIndex 参数
  Future<ui.Image> renderPage({
    required String path,
    required double viewportWidth,
    required double devicePixelRatio,
    required DocumentState state,
    required int pageIndex, // 新增：指定渲染哪一页
  }) async {
    // 注意：这里不要再用 state.nextRenderStamp() 全局防抖了，
    // 因为列表滚动时会同时请求多页，全局防抖会把并发请求杀掉。
    // 我们可以只打印日志，或者针对每一页做防抖（这里先简化，不做防抖）。

    final stamp = state.renderStamp;
    debugPrint(
      '[WriterRenderer] start#$stamp path=$path viewportW=$viewportWidth',
    );

    final doc = LibreOfficeKit.openDocument(path);
    try {
      final parts = doc.parts;
      final sizeTwips = doc.getSizeTwips();
      state.setPagesCount(parts);
      state.setDocSizeTwips(sizeTwips.wTwips, sizeTwips.hTwips);
      state.setTileMode(doc.tileMode);

      // 调试：看看 AllPageSize
      final json = doc.getCommandValues('.uno:AllPageSize');
      if (json.isNotEmpty) {
        debugPrint('[WriterRenderer] AllPageSize: $json');
      }

      final wTwips = sizeTwips.wTwips.toDouble().clamp(1, 1e9);
      final hTwipsTotal = sizeTwips.hTwips.toDouble().clamp(1, 1e12);
      final pages = parts > 0 ? parts : 1;

      // 平均每页高度
      final hPageTwips = (hTwipsTotal / pages).clamp(1.0, hTwipsTotal);

      // 这一行删掉或改掉：final pageIndex = state.currentPage...
      // 直接使用传入的 pageIndex
      final targetPage = pageIndex.clamp(0, pages - 1);
      final tilePosYTwips = (hPageTwips * targetPage).toInt();

      final scaleFactor = (state.zoom * devicePixelRatio).clamp(0.25, 8.0);
      final desiredPagePxW = (viewportWidth * scaleFactor).clamp(200.0, 8192.0);
      final scale = desiredPagePxW / wTwips;
      final canvasPxW = desiredPagePxW.round();
      final canvasPxH = (hPageTwips * scale).round().clamp(200, 8192);

      debugPrint(
        '[WriterRenderer]#$stamp pages=$pages current=$targetPage '
        'docTwips=${wTwips.toInt()}x${hTwipsTotal.toInt()} '
        'pageTwipsH=${hPageTwips.toInt()} '
        'canvas=${canvasPxW}x$canvasPxH scale=$scale dpr=$devicePixelRatio zoom=${state.zoom}',
      );

      final buffer = Uint8List(canvasPxW * canvasPxH * 4);

      doc.setClientZoom(
        tilePixelWidth: canvasPxW,
        tilePixelHeight: canvasPxH,
        tileTwipWidth: wTwips.toInt(),
        tileTwipHeight: hPageTwips.toInt(),
      );
      // doc.setClientVisibleArea(
      //   x: 0,
      //   y: tilePosYTwips,
      //   width: wTwips.toInt(),
      //   height: hPageTwips.toInt(),
      // );

      // paintTile 使用 targetPage 计算出的 tilePosYTwips
      doc.paintTile(
        buffer: buffer,
        canvasWidth: canvasPxW,
        canvasHeight: canvasPxH,
        tilePosX: 0,
        tilePosY: tilePosYTwips,
        tileWidth: wTwips.toInt(),
        tileHeight: hPageTwips.toInt(),
      );

      final isBGRA = (doc.tileMode == 1);

      // 裁切边缘
      final trimmed = _trimBorders(
        src: buffer,
        width: canvasPxW,
        height: canvasPxH,
        isBGRA: isBGRA,
      );

      debugPrint(
        '[WriterRenderer]#$stamp trimmed from ${canvasPxW}x$canvasPxH '
        'to ${trimmed.width}x${trimmed.height}',
      );

      final pf = isBGRA ? ui.PixelFormat.bgra8888 : ui.PixelFormat.rgba8888;

      // 填充 Alpha = 255 (不透明)，防止显示异常
      for (int i = 0; i < trimmed.buffer.length; i += 4) {
        trimmed.buffer[i + 3] = 0xFF;
      }

      final completer = Completer<ui.Image>();
      ui.decodeImageFromPixels(
        trimmed.buffer,
        trimmed.width,
        trimmed.height,
        pf,
        (img) => completer.complete(img),
        rowBytes: trimmed.width * 4,
      );
      final img = await completer.future;

      if (state.renderStamp != stamp) {
        debugPrint('[WriterRenderer]#$stamp outdated, drop image');
      } else {
        // 渲染完成，存入 state 缓存
        state.setPageImage(pageIndex, img, stamp);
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

  ({Uint8List buffer, int width, int height}) _trimBorders({
    required Uint8List src,
    required int width,
    required int height,
    required bool isBGRA,
  }) {
    if (width <= 0 || height <= 0) {
      return (buffer: src, width: width, height: height);
    }

    // 强制固定裁切策略：
    // 不再分析像素，直接按比例切掉边缘。
    // 经验值：上下各切掉 6% (通常黑边/白边都在上下)，左右各切掉 2%。
    // 这样能稳准狠地去掉 LOK 平均分页带来的误差区域。

    final trimTopRatio = 0.04; // 上边切 6%
    final trimBottomRatio = 0.06; // 下边切 6%
    final trimSideRatio = 0.04; // 左右各切 2%

    int top = (height * trimTopRatio).round();
    int bottom = height - (height * trimBottomRatio).round();
    int left = (width * trimSideRatio).round();
    int right = width - (width * trimSideRatio).round();

    // 边界检查，防止切没了
    if (left >= right || top >= bottom) {
      debugPrint(
        '[WriterRenderer] trimBorders: fixed trim too aggressive, skip',
      );
      return (buffer: src, width: width, height: height);
    }

    final newW = right - left;
    final newH = bottom - top;

    debugPrint(
      '[WriterRenderer] Fixed trim: top=$top bottom=$bottom left=$left right=$right',
    );

    final dst = Uint8List(newW * newH * 4);

    for (int y = 0; y < newH; y++) {
      final srcRowStart = ((top + y) * width + left) * 4;
      final dstRowStart = y * newW * 4;
      dst.setRange(dstRowStart, dstRowStart + newW * 4, src, srcRowStart);
    }

    return (buffer: dst, width: newW, height: newH);
  }
}
