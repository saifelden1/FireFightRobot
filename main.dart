import 'dart:io';
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

void main() {
  WidgetsFlutterBinding.ensureInitialized();
  SystemChrome.setPreferredOrientations([
    DeviceOrientation.landscapeLeft,
    DeviceOrientation.landscapeRight,
  ]);
  runApp(const MaterialApp(home: RobotController(), debugShowCheckedModeBanner: false));
}

class RobotStep {
  final String command;
  final Duration delay;
  RobotStep(this.command, this.delay);
}

class RobotController extends StatefulWidget {
  const RobotController({super.key});
  @override
  State<RobotController> createState() => _RobotControllerState();
}

class _RobotControllerState extends State<RobotController> with SingleTickerProviderStateMixin {
  RawDatagramSocket? _udpSocket;
  final String esp32Ip = "192.168.4.1";
  final int port = 8888;
  bool isConnected = false;

  String currentLang = 'ar';
  double moveX = 0, moveY = 0;
  double armX = 0, armY = 0;
  String lastSentCommand = "";
  late AnimationController _blinkController;

  bool isPlayingRoute = false;
  bool isRecording = false;
  List<RobotStep> currentRecording = [];
  Map<String, List<RobotStep>> savedRoutes = {};
  DateTime? lastCommandTime;

  final Map<String, Map<String, String>> localizedText = {
    'en': {
      'connect': 'Connect WiFi', 'connected': 'WiFi Linked', 'disconnect': 'Disconnect',
      'save_route': 'Save Route', 'route_name': 'Name', 'cancel': 'Cancel',
      'save': 'Save', 'history': 'History', 'delete': 'Delete', 'start': 'Start',
      'repeat_count': 'Repeat', 'no_routes': 'No routes', 'select_lang': 'Language',
      'arm': 'Water Arm', 'confirm_delete': 'Are you sure?', 'delete_msg': 'Permanently deleted.',
      'recording_msg': 'Recording...', 'playing_msg': 'Executing Route...', 'stop_force': 'STOP',
      'no_bt': 'WiFi not connected!'
    },
    'ar': {
      'connect': 'اتصال واي فاي', 'connected': 'تم الربط', 'disconnect': 'قطع الاتصال',
      'save_route': 'حفظ المسار', 'route_name': 'اسم المسار', 'cancel': 'إلغاء',
      'save': 'حفظ', 'history': 'المسارات', 'delete': 'حذف', 'start': 'ابدأ',
      'repeat_count': 'تكرار', 'no_routes': 'لا يوجد مسارات', 'select_lang': 'اللغة',
      'arm': 'ذراع المياه', 'confirm_delete': 'تأكيد الحذف', 'delete_msg': 'هل أنت متأكد من حذف هذا المسار نهائياً؟',
      'recording_msg': 'جارٍ التسجيل...', 'playing_msg': 'جاري تنفيذ المسار حالياً', 'stop_force': 'إيقاف',
      'no_bt': 'الواي فاي غير متصل!'
    },
  };

  @override
  void initState() {
    super.initState();
    _blinkController = AnimationController(vsync: this, duration: const Duration(milliseconds: 500))
      ..addStatusListener((status) {
        if (status == AnimationStatus.completed) _blinkController.reverse();
        else if (status == AnimationStatus.dismissed) _blinkController.forward();
      });
  }

  @override
  void dispose() {
    _blinkController.dispose();
    _udpSocket?.close();
    super.dispose();
  }

  String tr(String key) => localizedText[currentLang]![key] ?? key;

  void _connectWiFi() async {
    try {
      _udpSocket = await RawDatagramSocket.bind(InternetAddress.anyIPv4, 0);
      setState(() { isConnected = true; });
      print("✅ Connected to Robot");
    } catch (e) {
      print("❌ Not Connected: $e");
    }
  }

  void _disconnectWiFi() {
    _udpSocket?.close();
    setState(() { isConnected = false; });
    print("🔴 Not Connected");
  }

  void _showNotConnectedSnackbar() {
    ScaffoldMessenger.of(context).clearSnackBars();
    ScaffoldMessenger.of(context).showSnackBar(
      SnackBar(
        content: const Row(
          children: [
            Icon(Icons.wifi_off, color: Colors.white),
            SizedBox(width: 10),
            Text("Not Connected!", style: TextStyle(color: Colors.white, fontWeight: FontWeight.bold)),
          ],
        ),
        backgroundColor: Colors.red.shade700,
        duration: const Duration(seconds: 2),
        behavior: SnackBarBehavior.floating,
        shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(12)),
      ),
    );
  }

  void _sendCommand(String command) {
    if (!isConnected || _udpSocket == null) {
      _showNotConnectedSnackbar();
      return;
    }

    if (isRecording) {
      final now = DateTime.now();
      final delay = lastCommandTime == null ? Duration.zero : now.difference(lastCommandTime!);
      currentRecording.add(RobotStep(command, delay));
      lastCommandTime = now;
    }

    if (command == lastSentCommand) return;
    _udpSocket!.send(command.codeUnits, InternetAddress(esp32Ip), port);
    lastSentCommand = command;
    print("🚀 [UDP] Sent: $command to $esp32Ip");
  }

  void _playRoute(String name, List<RobotStep> route, int repeatCount) async {
    if (route.isEmpty) return;
    setState(() => isPlayingRoute = true);
    _showPlayingOverlay(name);
    try {
      for (int i = 0; i < repeatCount; i++) {
        if (!isPlayingRoute) break;
        for (var step in route) {
          if (!isPlayingRoute) break;
          await Future.delayed(step.delay == Duration.zero ? const Duration(milliseconds: 50) : step.delay);
          if (isConnected && _udpSocket != null) {
            _udpSocket!.send(step.command.codeUnits, InternetAddress(esp32Ip), port);
          }
        }
      }
    } finally {
      if (mounted && isPlayingRoute) {
        setState(() => isPlayingRoute = false);
        Navigator.of(context, rootNavigator: true).pop();
      }
    }
  }

  Widget _buildTopBar() {
    return Row(
      mainAxisAlignment: MainAxisAlignment.spaceBetween,
      children: [
        Row(
          children: [
            _topBtn(
                isConnected ? _disconnectWiFi : _connectWiFi,
                isConnected ? tr('connected') : tr('connect'),
                isConnected ? Colors.green : Colors.blue,
                Icons.wifi
            ),
          ],
        ),
        Row(children: [
          _iconBtn(_showLanguageDialog, Icons.language, Colors.orange),
          const SizedBox(width: 10),
          CustomAnimatedBtn(
            onTap: () {
              setState(() {
                if (!isRecording) { isRecording = true; currentRecording.clear(); lastCommandTime = DateTime.now(); _blinkController.repeat(); }
                else { isRecording = false; _blinkController.stop(); _blinkController.value = 1.0; _showSaveDialog(); }
              });
            },
            child: FadeTransition(
              opacity: isRecording ? _blinkController : const AlwaysStoppedAnimation(1.0),
              child: Container(
                padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 6),
                decoration: BoxDecoration(color: isRecording ? Colors.red.withOpacity(0.2) : Colors.white24, borderRadius: BorderRadius.circular(20), border: Border.all(color: isRecording ? Colors.red : Colors.white)),
                child: Row(children: [
                  Icon(isRecording ? Icons.stop : Icons.fiber_manual_record, color: Colors.red, size: 18),
                  if (isRecording) ...[const SizedBox(width: 5), const Text("REC", style: TextStyle(color: Colors.red, fontWeight: FontWeight.bold, fontSize: 12))]
                ]),
              ),
            ),
          ),
          const SizedBox(width: 10),
          _iconBtn(_showSavedRoutes, Icons.history, Colors.blue),
        ]),
      ],
    );
  }

  @override
  Widget build(BuildContext context) {
    return Directionality(
      textDirection: currentLang == 'ar' ? TextDirection.rtl : TextDirection.ltr,
      child: Scaffold(
        backgroundColor: Colors.black,
        body: Stack(
          children: [
            Positioned.fill(
              child: Image.asset(
                "assets/background.jpg",
                fit: BoxFit.cover,
                errorBuilder: (context, error, stackTrace) => Container(color: Colors.grey[900]),
              ),
            ),
            Positioned(top: 20, left: 20, right: 20, child: _buildTopBar()),
            Positioned(
              top: 75, left: 0, right: 0,
              child: Center(
                child: Container(
                  padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 6),
                  decoration: BoxDecoration(
                    color: isConnected ? Colors.green.withOpacity(0.85) : Colors.red.withOpacity(0.85),
                    borderRadius: BorderRadius.circular(20),
                  ),
                  child: Row(
                    mainAxisSize: MainAxisSize.min,
                    children: [
                      Icon(isConnected ? Icons.wifi : Icons.wifi_off, color: Colors.white, size: 16),
                      const SizedBox(width: 6),
                      Text(
                        isConnected ? "Connected" : "Not Connected",
                        style: const TextStyle(color: Colors.white, fontWeight: FontWeight.bold, fontSize: 13),
                      ),
                    ],
                  ),
                ),
              ),
            ),
            Positioned(bottom: 30, left: 50, child: _buildJoystick('F', 'B', 'L', 'R', Colors.white, true)),
            Align(alignment: Alignment.bottomCenter, child: Padding(
              padding: const EdgeInsets.only(bottom: 25),
              child: CustomAnimatedBtn(onTap: () => _sendCommand('W'), child: Container(
                width: 100, height: 100, decoration: BoxDecoration(shape: BoxShape.circle, color: Colors.blue.withOpacity(0.9), border: Border.all(color: Colors.white, width: 4)),
                child: const Center(child: Text("H₂O", style: TextStyle(fontSize: 24, fontWeight: FontWeight.bold, color: Colors.white))),
              )),
            )),
            Positioned(bottom: 30, right: 50, child: Column(children: [
              Text(tr('arm'), style: const TextStyle(color: Colors.white, fontWeight: FontWeight.bold, fontSize: 16)),
              const SizedBox(height: 10),
              _buildJoystick('Z', 'X', 'V', 'C', Colors.blueAccent, false),
            ])),
            if (isRecording)
              Positioned(top: 80, left: 0, right: 0, child: Center(child: FadeTransition(opacity: _blinkController, child: Container(padding: const EdgeInsets.symmetric(horizontal: 20, vertical: 10), decoration: BoxDecoration(color: Colors.red.withOpacity(0.8), borderRadius: BorderRadius.circular(30), border: Border.all(color: Colors.white, width: 2)), child: Text(tr('recording_msg'), style: const TextStyle(color: Colors.white, fontWeight: FontWeight.bold)))))),
          ],
        ),
      ),
    );
  }

  Widget _buildJoystick(String up, String down, String left, String right, Color color, bool isMoveJoystick) {
    return Container(
      width: 140, height: 140,
      decoration: BoxDecoration(shape: BoxShape.circle, color: Colors.black45, border: Border.all(color: color.withOpacity(0.3), width: 2)),
      child: GestureDetector(
        onPanUpdate: (details) {
          if (isPlayingRoute) return;
          setState(() {
            double x = details.localPosition.dx - 70;
            double y = details.localPosition.dy - 70;
            if (isMoveJoystick) { moveX = x.clamp(-50, 50); moveY = y.clamp(-50, 50); }
            else { armX = x.clamp(-50, 50); armY = y.clamp(-50, 50); }
            if (y < -25) _sendCommand(up); else if (y > 25) _sendCommand(down); else if (x < -25) _sendCommand(left); else if (x > 25) _sendCommand(right);
          });
        },
        onPanEnd: (_) => setState(() {
          if (isMoveJoystick) {
            moveX = 0;
            moveY = 0;
            _sendCommand('S'); // تم إضافة هذا السطر لإيقاف حركة الروبوت
          } else {
            armX = 0;
            armY = 0;
            // لو حابب توقف ذراع المياه برضه عند رفع الإيد ممكن تضيف _sendCommand('StopArm') هنا
          }
          lastSentCommand = "";
        }),
        child: Stack(alignment: Alignment.center, children: [
          Transform.translate(
            offset: Offset(isMoveJoystick ? moveX : armX, isMoveJoystick ? moveY : armY),
            child: Container(width: 55, height: 55, decoration: BoxDecoration(shape: BoxShape.circle, color: color.withOpacity(0.8)), child: const Icon(Icons.control_camera, color: Colors.white, size: 28)),
          ),
        ]),
      ),
    );
  }

  void _showPlayingOverlay(String name) {
    showDialog(
      context: context,
      barrierDismissible: false,
      builder: (context) => Dialog(
        backgroundColor: Colors.transparent,
        child: Container(
          padding: const EdgeInsets.all(20),
          decoration: BoxDecoration(
            color: Colors.black.withOpacity(0.85),
            borderRadius: BorderRadius.circular(16),
          ),
          child: Column(
            mainAxisSize: MainAxisSize.min,
            mainAxisAlignment: MainAxisAlignment.center,
            children: [
              const CircularProgressIndicator(color: Colors.orange),
              const SizedBox(height: 16),
              Text(tr('playing_msg'), style: const TextStyle(color: Colors.white), textAlign: TextAlign.center),
              const SizedBox(height: 8),
              Text(name, style: const TextStyle(color: Colors.orange, fontSize: 22, fontWeight: FontWeight.bold), textAlign: TextAlign.center),
              const SizedBox(height: 20),
              ElevatedButton(
                style: ElevatedButton.styleFrom(backgroundColor: Colors.red),
                onPressed: () { setState(() => isPlayingRoute = false); Navigator.pop(context); },
                child: Text(tr('stop_force'), style: const TextStyle(color: Colors.white)),
              ),
            ],
          ),
        ),
      ),
    );
  }

  void _showSavedRoutes() {
    showModalBottomSheet(context: context, builder: (context) => Container(padding: const EdgeInsets.all(20), child: savedRoutes.isEmpty ? Center(child: Text(tr('no_routes'))) : ListView.builder(itemCount: savedRoutes.keys.length, itemBuilder: (context, index) { String name = savedRoutes.keys.elementAt(index); return ListTile(leading: const Icon(Icons.history), title: Text(name), trailing: IconButton(icon: const Icon(Icons.delete, color: Colors.red), onPressed: () { setState(() => savedRoutes.remove(name)); Navigator.pop(context); }), onTap: () { Navigator.pop(context); _showRepeatDialog(name); }); })));
  }

  void _showRepeatDialog(String routeName) {
    TextEditingController c = TextEditingController(text: "1");
    showDialog(
      context: context,
      builder: (context) => AlertDialog(
        title: Text(routeName, overflow: TextOverflow.ellipsis),
        content: SizedBox(
          width: double.maxFinite,
          child: TextField(
            controller: c,
            keyboardType: TextInputType.number,
            decoration: InputDecoration(labelText: tr('repeat_count')),
          ),
        ),
        actions: [
          TextButton(onPressed: () => Navigator.pop(context), child: Text(tr('cancel'))),
          ElevatedButton(onPressed: () { Navigator.pop(context); _playRoute(routeName, savedRoutes[routeName]!, int.parse(c.text)); }, child: Text(tr('start'))),
        ],
      ),
    );
  }

  void _showLanguageDialog() {
    showDialog(context: context, builder: (context) => AlertDialog(title: Text(tr('select_lang')), content: Column(mainAxisSize: MainAxisSize.min, children: [_langTile("العربية", 'ar'), _langTile("English", 'en')])));
  }

  Widget _langTile(String title, String code) => ListTile(title: Text(title), onTap: () { setState(() => currentLang = code); Navigator.pop(context); });
  Widget _topBtn(VoidCallback onTap, String label, Color color, IconData icon) => CustomAnimatedBtn(onTap: onTap, child: Container(padding: const EdgeInsets.symmetric(horizontal: 15, vertical: 8), decoration: BoxDecoration(color: Colors.white.withOpacity(0.9), borderRadius: BorderRadius.circular(20)), child: Row(children: [Icon(icon, color: color, size: 20), const SizedBox(width: 8), Text(label, style: TextStyle(color: Colors.blue[900], fontWeight: FontWeight.bold))])));
  Widget _iconBtn(VoidCallback onTap, IconData icon, Color color) => CustomAnimatedBtn(onTap: onTap, child: CircleAvatar(radius: 20, backgroundColor: color, child: Icon(icon, color: Colors.white, size: 22)));
  void _showSaveDialog() { TextEditingController c = TextEditingController(); showDialog(context: context, builder: (context) => AlertDialog(title: Text(tr('save_route')), content: TextField(controller: c, decoration: InputDecoration(hintText: tr('route_name'))), actions: [TextButton(onPressed: () => Navigator.pop(context), child: Text(tr('cancel'))), ElevatedButton(onPressed: () { if (c.text.isNotEmpty) setState(() { savedRoutes[c.text] = List.from(currentRecording); currentRecording.clear(); }); Navigator.pop(context); }, child: Text(tr('save')))])); }
}

class CustomAnimatedBtn extends StatefulWidget {
  final Widget child; final VoidCallback onTap;
  const CustomAnimatedBtn({super.key, required this.child, required this.onTap});
  @override State<CustomAnimatedBtn> createState() => _CustomAnimatedBtnState();
}

class _CustomAnimatedBtnState extends State<CustomAnimatedBtn> {
  double _scale = 1.0;
  @override Widget build(BuildContext context) { return GestureDetector(onTapDown: (_) => setState(() => _scale = 0.9), onTapUp: (_) => setState(() => _scale = 1.0), onTap: widget.onTap, child: AnimatedScale(scale: _scale, duration: const Duration(milliseconds: 100), child: widget.child)); }
}
