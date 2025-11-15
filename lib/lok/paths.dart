import 'dart:io';
import 'package:flutter/foundation.dart';
import 'package:path/path.dart' as path;
import 'loader.dart'; // for setupEnvironment

class LokPaths {
  LokPaths._();

  // Absolute path to your instdir on this machine
  static const instdirFs =
      '/home/axiaobo/文档/flutter projects/libre_office_modern/assets/libreoffice/instdir';

  /// Get the LibreOffice installation directory path
  static Future<String> getInstdirPath() async {
    // Always use the specified absolute path
    return instdirFs;
  }

  /// Setup runtime environment (create symbolic links, set environment variables, etc.)
  static Future<void> setupRuntimeEnvironment(String instdirPath) async {
    // Delegate to Loader (uses libc.setenv; Platform.environment is read-only)
    await LibreOfficeLoader.setupEnvironment(instdirPath);
  }

  // 本地路径按你当前环境填写
  static const wrapperSo =
      '/home/axiaobo/文档/flutter projects/libre_office_modern/native/build/liblok_wrapper.so';

  // instdir/profile 使用 vnd.sun.star.pathname
  static const installVnd = 'vnd.sun.star.pathname:/home/axiaobo/lo_env/loinst';
  static const profileVnd =
      'vnd.sun.star.pathname:/home/axiaobo/lo_env/profile';

  // 供示例使用的文档（亦可在 UI 中选择文件）
  static const sampleDoc = '/home/axiaobo/下载/7月5日国赛集训.odt';
}
