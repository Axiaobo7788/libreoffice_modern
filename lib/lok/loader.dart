import 'dart:ffi' as ffi;
import 'dart:io';
import 'package:ffi/ffi.dart';
import 'package:flutter/foundation.dart';
import 'package:path/path.dart' as path;

// Use libc.setenv to modify process environment (Platform.environment is read-only).
// Native C signature: int setenv(const char* name, const char* value, int overwrite);
typedef _SetenvNative =
    ffi.Int32 Function(
      ffi.Pointer<Utf8>, // name
      ffi.Pointer<Utf8>, // value
      ffi.Int32, // overwrite
    );

// Dart signature
typedef _SetenvDart = int Function(ffi.Pointer<Utf8>, ffi.Pointer<Utf8>, int);

class _Env {
  static final _libc = ffi.DynamicLibrary.open('libc.so.6');
  static final _setenv = _libc.lookupFunction<_SetenvNative, _SetenvDart>(
    'setenv',
  );

  static void set(String k, String v, {bool overwrite = true}) {
    // Convert to C strings and call setenv
    final kb = k.toNativeUtf8(), vb = v.toNativeUtf8();
    _setenv(kb, vb, overwrite ? 1 : 0);
    malloc.free(kb);
    malloc.free(vb);
  }
}

class LibreOfficeLoader {
  // Guard to run env setup only once
  static bool _envConfigured = false;

  /// Attempt to load dynamic library and detect symbols (pass instdir path)
  // static void runLokSmokeTest(String instdirPath) {
  //   final programDir = '$instdirPath/program';

  //   if (!Directory(programDir).existsSync()) {
  //     debugPrint('[LOK][SMOKE] Program directory does not exist: $programDir');
  //     return;
  //   }

  //   final fundamental = File('$programDir/fundamentalrc');
  //   if (!fundamental.existsSync()) {
  //     debugPrint('[LOK][SMOKE] Missing fundamentalrc: ${fundamental.path}');
  //   }

  //   final libPath = _pickLokLibrary(programDir);
  //   if (libPath == null) {
  //     debugPrint(
  //       '[LOK][SMOKE] No available LOK library found, candidates: $_candidates',
  //     );
  //     return;
  //   }

  //   debugPrint('[LOK][SMOKE] Preparing to load: $libPath');

  //   try {
  //     final lib = ffi.DynamicLibrary.open(libPath); // FIX: ffi prefix

  //     bool hasSymbol(String sym) {
  //       try {
  //         lib.lookup<ffi.NativeFunction<ffi.Void Function()>>(
  //           sym,
  //         ); // FIX: ffi prefix
  //         return true;
  //       } catch (_) {
  //         return false;
  //       }
  //     }

  //     final hasLokInit = hasSymbol('lok_init');
  //     final hasLokInit2 = hasSymbol('lok_init_2');
  //     final hasLibreOfficeKitHook = hasSymbol('libreofficekit_hook');

  //     debugPrint(
  //       '[LOK][SMOKE] libreofficekit_hook: ${hasLibreOfficeKitHook ? 'Found' : 'Not found'}',
  //     );

  //     if (!hasLokInit && !hasLokInit2 && !hasLibreOfficeKitHook) {
  //       debugPrint('[LOK][SMOKE] No known initialization symbols found');
  //     } else {
  //       debugPrint(
  //         '[LOK][SMOKE] Dynamic library loaded successfully, ready to implement init/open/paintTile.',
  //       );
  //     }
  //   } catch (e, st) {
  //     debugPrint('[LOK][SMOKE] Load failed: $e');
  //     debugPrint(st.toString());
  //   }
  // }

  // Configure LibreOffice runtime before calling any LOK API.
  // Comments are in English.
  static Future<void> setupEnvironment(String instdirFs) async {
    if (_envConfigured) {
      // Already configured; avoid duplicate logs and changes.
      return;
    }
    final program = path.join(instdirFs, 'program');
    final fundamental = path.join(program, 'fundamentalrc');
    final ure = 'vnd.sun.star.pathname:$fundamental';

    // Critical env for dlopen and bootstrap
    _Env.set('LD_LIBRARY_PATH', program);
    _Env.set('URE_BOOTSTRAP', ure);

    // Headless/plugin selection
    _Env.set('SAL_USE_VCLPLUGIN', 'gen'); // or 'gtk3' if needed
    _Env.set('OOO_DISABLE_RECOVERY', '1');
    _Env.set('VCL_HIDE_WINDOWS', '1');
    _Env.set('LC_NUMERIC', 'C');

    // Optional: ensure UTF-8 locale for non-ASCII paths
    _Env.set('LANG', 'en_US.UTF-8', overwrite: false);
    _Env.set('LC_ALL', 'en_US.UTF-8', overwrite: false);

    debugPrint('[ENV] LD_LIBRARY_PATH=$program');
    debugPrint('[ENV] URE_BOOTSTRAP=$ure');

    _envConfigured = true;
  }

  // Verify required files inside instdir exist.
  static Future<bool> verifyInstallation(String instDir) async {
    final requiredFiles = <String>[
      'program/fundamentalrc',
      'program/bootstraprc',
      'program/versionrc',
      'program/libsofficeapp.so',
      'program/types.rdb',
      'program/services.rdb',
    ];

    for (final file in requiredFiles) {
      final fullPath = path.join(instDir, file);
      if (!await File(fullPath).exists()) {
        debugPrint('[ENV] ✗ Missing critical file: $file');
        return false;
      }
    }
    debugPrint('[ENV] ✓ All critical configuration files verified');
    return true;
  }

  // --- Smoke test code  ---
  // The following block is intentionally commented out.
  // It is not needed for production and may introduce FFI fragility.
  //
  // static const List<String> _candidates = [
  //   'libsofficeapp.so',
  //   'libmergedlo.so',
  //   'liblibreofficekitgtk.so',
  // ];
  //
  // static String? _pickLokLibrary(String programDir) { ... }
  // static void runLokSmokeTest(String instdirPath) { ... }
}
