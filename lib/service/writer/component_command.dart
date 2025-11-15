import 'dart:io';
import 'package:file_picker/file_picker.dart';
import 'package:flutter/foundation.dart';
import 'package:flutter/services.dart';
import 'package:flutter/material.dart';
import 'package:provider/provider.dart'; // 添加以启用 ctx.read<T>()
import 'document_state.dart';
import '../../component/module.dart';

class WriterCommandRegistry {
  Future<void> execute(BuildContext ctx, MenuAction action) async {
    final ds = ctx.read<DocumentState>();
    switch (action.id) {
      case 'file.open':
        await _openFile(ctx, ds);
        break;
      case 'file.exit':
        await _exitApp();
        break;
      case 'view.zoomIn':
        ds.setZoom(ds.zoom * 1.1);
        break;
      case 'view.zoomOut':
        ds.setZoom(ds.zoom / 1.1);
        break;
      case 'view.fitWidth':
        ds.setZoom(1.0);
        break;
      default:
        debugPrint('[WRITER_CMD] unhandled: ${action.id}');
        break;
    }
  }

  Future<void> _openFile(BuildContext ctx, DocumentState ds) async {
    try {
      ds.markLoading('Opening…');
      final result = await FilePicker.platform.pickFiles(
        allowMultiple: false,
        type: FileType.custom,
        allowedExtensions: [
          // Writer friendly
          'odt', 'ott', 'doc', 'docx', 'rtf', 'txt', 'html', 'md',
          // 也允许直接打开 pdf（后续可直接渲染/或转为PDF）
          'pdf',
        ],
      );
      if (result == null || result.files.isEmpty) {
        ds.markReady('Cancelled');
        return;
      }
      final path = result.files.single.path;
      if (path == null || path.isEmpty) {
        ds.setError('Invalid file');
        return;
      }
      debugPrint('[WRITER_CMD] open: $path');
      ds.setDocumentPath(path);
      // 后续：在这里触发实际 LOK 打开与第一页渲染
      ds.markReady('Ready');
    } catch (e, st) {
      debugPrint('[WRITER_CMD] open error: $e\n$st');
      ds.setError('$e');
    }
  }

  Future<void> _exitApp() async {
    debugPrint('[WRITER_CMD] exit app');
    try {
      await SystemNavigator.pop(); // 桌面可用；若无效则 fallback
    } catch (_) {
      exit(0);
    }
  }
}
