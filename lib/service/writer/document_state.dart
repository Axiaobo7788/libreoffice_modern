import 'package:flutter/foundation.dart';

/// Twips size holder (1 twip = 1/1440 inch).
class TwipsSize {
  final int wTwips;
  final int hTwips;
  const TwipsSize(this.wTwips, this.hTwips);
}

/// Minimal document state for Writer.
/// Only holds data and simple mutations; no I/O or rendering here.
class DocumentState extends ChangeNotifier {
  String? docPath;
  bool isLoading = false;
  String? error;

  int totalPages = 0; // LOK parts
  int _currentPage = 0;
  int get currentPage => _currentPage;

  double zoom = 1.0; // 1.0 means "fit width" later by convention
  int dpi = 96; // default DPI for rendering
  int tileMode = 0; // 0=RGBA, 1=BGRA

  TwipsSize docSizeTwips = const TwipsSize(0, 0);

  int renderStamp = 0; // used to invalidate outdated frames
  String statusText = 'Ready';

  // Derived helpers
  bool get hasError => error != null;
  String get zoomLabel => '${(zoom * 100).round()}%';

  void reset() {
    debugPrint('[DOCSTATE] reset');
    docPath = null;
    isLoading = false;
    error = null;
    totalPages = 0;
    _currentPage = 0;
    zoom = 1.0;
    dpi = 96;
    tileMode = 0;
    docSizeTwips = const TwipsSize(0, 0);
    renderStamp = 0;
    statusText = 'Ready';
    notifyListeners();
  }

  void setDocumentPath(String path) {
    debugPrint('[DOCSTATE] setDocumentPath: $path');
    docPath = path;
    notifyListeners();
  }

  void setPagesCount(int count) {
    debugPrint('[DOCSTATE] setPagesCount: $count');
    totalPages = count;
    if (_currentPage >= totalPages)
      _currentPage = (totalPages == 0) ? 0 : (totalPages - 1);
    notifyListeners();
  }

  void setPage(int index) {
    final clamped = index.clamp(0, (totalPages == 0) ? 0 : (totalPages - 1));
    debugPrint('[DOCSTATE] setPage: $index -> $clamped');
    _currentPage = clamped;
    notifyListeners();
  }

  void setZoom(double z) {
    final nz = z.clamp(0.1, 5.0);
    debugPrint('[DOCSTATE] setZoom: $z -> $nz');
    zoom = nz;
    notifyListeners();
  }

  void setDocSizeTwips(int w, int h) {
    debugPrint('[DOCSTATE] setDocSizeTwips: ${w}x$h twips');
    docSizeTwips = TwipsSize(w, h);
    notifyListeners();
  }

  void setTileMode(int mode) {
    debugPrint('[DOCSTATE] setTileMode: $mode');
    tileMode = mode;
    notifyListeners();
  }

  void markLoading([String msg = 'Loading...']) {
    isLoading = true;
    statusText = msg;
    error = null;
    debugPrint('[DOCSTATE] markLoading: $msg');
    notifyListeners();
  }

  void markReady([String msg = 'Ready']) {
    isLoading = false;
    statusText = msg;
    debugPrint('[DOCSTATE] markReady: $msg');
    notifyListeners();
  }

  void setError(String message) {
    isLoading = false;
    error = message;
    statusText = 'Error';
    debugPrint('[DOCSTATE] setError: $message');
    notifyListeners();
  }

  int nextRenderStamp() {
    renderStamp += 1;
    debugPrint('[DOCSTATE] nextRenderStamp -> $renderStamp');
    return renderStamp;
  }

  void gotoPage(int page) {
    if (page < 0 || page >= totalPages) return;
    _currentPage = page;
    notifyListeners();
  }

  void nextPage() => gotoPage(_currentPage + 1);
  void prevPage() => gotoPage(_currentPage - 1);
}
