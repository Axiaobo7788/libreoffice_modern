import 'dart:ui' as ui;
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
  int get pagesCount => totalPages; // <== 新增这一行

  int _currentPage = 0;
  int get currentPage => _currentPage;

  // Zoom factor for rendering and layout.
  // 1.0 means "fit width" (based on viewportWidth passed to renderer).
  double zoom = 1.0;
  int dpi = 96; // default DPI for rendering
  int tileMode = 0; // 0=RGBA, 1=BGRA

  TwipsSize docSizeTwips = const TwipsSize(0, 0);

  int renderStamp = 0; // used to invalidate outdated frames
  String statusText = 'Ready';

  // Derived helpers
  bool get hasError => error != null;
  String get zoomLabel => '${(zoom * 100).round()}%';

  // 原来的 single image 可能会废弃，或者留作当前视口中心页的引用
  // ui.Image? _pageImage;

  // 新增：页面缓存，key 是页码 (0-based)
  final Map<int, ui.Image> _pageCache = {};
  final Map<int, int> _pageStamp = {};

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
    _pageStamp.clear();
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

  // 获取指定页的缓存
  ui.Image? getPageImage(int index) => _pageCache[index];

  int? getPageStamp(int index) => _pageStamp[index];

  // 存入缓存
  void setPageImage(int index, ui.Image img, int stamp) {
    _pageCache[index] = img;
    _pageStamp[index] = stamp;
    notifyListeners();
  }

  // 清理所有缓存（比如缩放改变时）
  void clearCache() {
    _pageCache.clear();
    notifyListeners();
  }

  // 修改 setZoom，缩放变了必须清空缓存重绘
  void setZoom(double z) {
    // 放宽最小缩放到 0.1，避免在 25% 附近“卡死”；最大仍为 4.0。
    final next = z.clamp(0.1, 4.0);
    // 放宽阈值，避免在 1.0 附近被吞掉（原来 1e-4 太严格）。
    if ((zoom - next).abs() < 0.00001) return;
    zoom = next;
    renderStamp += 1; // bump generation;旧图可继续显示，但视为过期
    notifyListeners();
  }

  void zoomIn() => setZoom(zoom * 1.1);

  void zoomOut() => setZoom(zoom / 1.1);

  void resetZoom() => setZoom(1.0);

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
