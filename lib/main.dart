import 'package:flutter/material.dart';
import 'lok/api.dart';
import 'lok/loader.dart';
import 'lok/paths.dart';
import 'viewer/writer/writer.dart';

void main() async {
  WidgetsFlutterBinding.ensureInitialized();
  try {
    final instdirPath = await LokPaths.getInstdirPath();
    debugPrint('[MAIN] instdirPath: $instdirPath');

    final ok = await LibreOfficeLoader.verifyInstallation(instdirPath);
    if (!ok) {
      debugPrint('[MAIN] ✗ instdir verification failed');
      runApp(
        const MaterialApp(
          home: Scaffold(body: Center(child: Text('Verify failed'))),
        ),
      );
      return;
    }

    await LokPaths.setupRuntimeEnvironment(instdirPath);
    await LibreOfficeKit.initialize(
      instdirPath: instdirPath,
      wrapperLibPath: LokPaths.wrapperSo,
    );
    debugPrint('[MAIN] ✓ LibreOfficeKit initialization complete');

    runApp(const LibreOfficeApp());
  } catch (e, st) {
    debugPrint('[MAIN] ❌ Initialization failed: $e');
    debugPrint(st.toString());
    runApp(
      const MaterialApp(
        home: Scaffold(body: Center(child: Text('Init failed'))),
      ),
    );
  }
}

class LibreOfficeApp extends StatelessWidget {
  const LibreOfficeApp({super.key});

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'LibreOffice Modern',
      debugShowCheckedModeBanner: false,
      theme: ThemeData(
        useMaterial3: true,
        colorScheme: ColorScheme.fromSeed(seedColor: Colors.indigo),
      ),
      home: const WriterPage(),
    );
  }
}
