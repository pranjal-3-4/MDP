import 'dart:async';
import 'dart:convert';
import 'dart:math' as math;

import 'package:flutter/material.dart';
import 'package:shared_preferences/shared_preferences.dart';
import 'package:web_socket_channel/web_socket_channel.dart';

const bool _autoConnectOnLaunch = bool.fromEnvironment(
  'VOLTIQ_AUTO_CONNECT',
  defaultValue: false,
);

void main() => runApp(const WattwiseApp());

const ink = Color(0xFF13231F);
const paper = Color(0xFFF5F5EF);
const green = Color(0xFFB8F36B);
const muted = Color(0xFF78837D);

class DemoReading {
  const DemoReading({
    required this.time,
    required this.voltage,
    required this.current,
    required this.power,
    required this.energy,
    this.powerFactor = 0.91,
    this.frequency = 50.0,
  });

  final DateTime time;
  final double voltage;
  final double current;
  final double power;
  final double energy;
  final double powerFactor;
  final double frequency;
}

class ApplianceChartPoint {
  const ApplianceChartPoint({required this.time, required this.watts});
  final DateTime time;
  final double watts;
}

class ChartSample {
  const ChartSample({
    required this.label,
    required this.energy,
    required this.cost,
    required this.power,
    required this.voltage,
    required this.current,
  });

  final String label;
  final double energy;
  final double cost;
  final double power;
  final double voltage;
  final double current;
}

class WattwiseApp extends StatelessWidget {
  const WattwiseApp({super.key});

  @override
  Widget build(BuildContext context) => MaterialApp(
        title: 'VoltIQ',
        debugShowCheckedModeBanner: false,
        theme: ThemeData(
          useMaterial3: true,
          scaffoldBackgroundColor: paper,
          colorScheme: ColorScheme.fromSeed(seedColor: const Color(0xFF315C47)),
          fontFamily: 'Roboto',
        ),
        home: _autoConnectOnLaunch
            ? const DashboardShell(autoConnect: true)
            : const WelcomePage(),
      );
}

class WelcomePage extends StatelessWidget {
  const WelcomePage({super.key});

  @override
  Widget build(BuildContext context) => Scaffold(
        body: SafeArea(
          child: Center(
            child: ConstrainedBox(
              constraints: const BoxConstraints(maxWidth: 520),
              child: Padding(
                padding: const EdgeInsets.fromLTRB(26, 24, 26, 28),
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Container(
                      padding: const EdgeInsets.symmetric(
                        horizontal: 12,
                        vertical: 9,
                      ),
                      decoration: BoxDecoration(
                        color: Colors.white,
                        borderRadius: BorderRadius.circular(14),
                      ),
                      child: const Row(
                        mainAxisSize: MainAxisSize.min,
                        children: [
                          Icon(
                            Icons.add_photo_alternate_outlined,
                            color: muted,
                            size: 18,
                          ),
                          SizedBox(width: 8),
                          Text(
                            'VOLTIQ SMART PLUG',
                            style: TextStyle(
                              color: muted,
                              fontSize: 11,
                              fontWeight: FontWeight.w600,
                            ),
                          ),
                        ],
                      ),
                    ),
                    const Spacer(),
                    Center(
                      child: Container(
                        width: 190,
                        height: 190,
                        decoration: BoxDecoration(
                          color: const Color(0xFFE7F0DF),
                          shape: BoxShape.circle,
                          border: Border.all(color: Colors.white, width: 12),
                        ),
                        child: const Icon(
                          Icons.electric_meter_rounded,
                          size: 82,
                          color: Color(0xFF42634B),
                        ),
                      ),
                    ),
                    const SizedBox(height: 38),
                    const Text(
                      'See where your\nenergy goes.',
                      style: TextStyle(
                        color: ink,
                        fontSize: 37,
                        height: 1.08,
                        fontWeight: FontWeight.w800,
                        letterSpacing: -1.2,
                      ),
                    ),
                    const SizedBox(height: 13),
                    const Text(
                      'Understand appliance-level electricity use with clear readings, trends, and helpful insights.',
                      style:
                          TextStyle(color: muted, fontSize: 14, height: 1.55),
                    ),
                    const Spacer(),
                    SizedBox(
                      width: double.infinity,
                      height: 54,
                      child: FilledButton(
                        onPressed: () => Navigator.push(
                          context,
                          MaterialPageRoute(
                            builder: (_) => const StartChoicePage(),
                          ),
                        ),
                        style: FilledButton.styleFrom(
                          backgroundColor: ink,
                          foregroundColor: Colors.white,
                          shape: RoundedRectangleBorder(
                            borderRadius: BorderRadius.circular(17),
                          ),
                        ),
                        child: const Row(
                          mainAxisAlignment: MainAxisAlignment.center,
                          children: [
                            Text(
                              'Get started',
                              style: TextStyle(fontWeight: FontWeight.w800),
                            ),
                            SizedBox(width: 8),
                            Icon(Icons.arrow_forward_rounded, size: 18),
                          ],
                        ),
                      ),
                    ),
                    const SizedBox(height: 14),
                    const Center(
                      child: Text(
                        'VoltIQ · Live readings require the local backend',
                        textAlign: TextAlign.center,
                        style: TextStyle(color: muted, fontSize: 10),
                      ),
                    ),
                  ],
                ),
              ),
            ),
          ),
        ),
      );
}

class StartChoicePage extends StatelessWidget {
  const StartChoicePage({super.key});

  void _openDemo(BuildContext context) => Navigator.pushReplacement(
        context,
        MaterialPageRoute(builder: (_) => const DashboardShell()),
      );

  void _showAccountNotice(BuildContext context) => showDialog<void>(
        context: context,
        builder: (context) => AlertDialog(
          title: const Text('Accounts are coming later'),
          content: const Text(
            'Sign in and account creation are visual placeholders in this prototype.',
          ),
          actions: [
            TextButton(
              onPressed: () => Navigator.pop(context),
              child: const Text('Got it'),
            ),
          ],
        ),
      );

  @override
  Widget build(BuildContext context) => Scaffold(
        appBar: AppBar(
          backgroundColor: paper,
          leading: IconButton(
            onPressed: () => Navigator.pop(context),
            icon: const Icon(Icons.arrow_back_rounded, color: ink),
          ),
          title: const Text(
            'GET STARTED',
            style: TextStyle(
              color: muted,
              fontSize: 11,
              fontWeight: FontWeight.w800,
              letterSpacing: 1.4,
            ),
          ),
          centerTitle: true,
        ),
        body: SafeArea(
          top: false,
          child: Center(
            child: ConstrainedBox(
              constraints: const BoxConstraints(maxWidth: 520),
              child: ListView(
                padding: const EdgeInsets.fromLTRB(23, 18, 23, 28),
                children: [
                  const Text(
                    'How would you\nlike to begin?',
                    style: TextStyle(
                      color: ink,
                      fontSize: 31,
                      height: 1.1,
                      fontWeight: FontWeight.w800,
                      letterSpacing: -.8,
                    ),
                  ),
                  const SizedBox(height: 9),
                  const Text(
                    'Choose a way to explore appliance energy monitoring.',
                    style: TextStyle(color: muted, fontSize: 13),
                  ),
                  const SizedBox(height: 25),
                  SizedBox(
                    height: 58,
                    child: FilledButton.icon(
                      onPressed: () => _openDemo(context),
                      icon: const Icon(Icons.play_arrow_rounded),
                      label: const Text(
                        'Try the demo',
                        style: TextStyle(fontWeight: FontWeight.w800),
                      ),
                      style: FilledButton.styleFrom(
                        backgroundColor: ink,
                        foregroundColor: Colors.white,
                        shape: RoundedRectangleBorder(
                          borderRadius: BorderRadius.circular(17),
                        ),
                      ),
                    ),
                  ),
                  const Padding(
                    padding: EdgeInsets.symmetric(vertical: 10),
                    child: Center(
                      child: Text(
                        'Explore with simulated readings',
                        style: TextStyle(color: muted, fontSize: 10),
                      ),
                    ),
                  ),
                  _StartOptionCard(
                    icon: Icons.wifi_tethering_rounded,
                    title: 'Connect a device',
                    subtitle:
                        'See what you’ll need to prepare for Wi-Fi setup.',
                    tint: const Color(0xFFE1EEDD),
                    onTap: () => Navigator.push(
                      context,
                      MaterialPageRoute(
                          builder: (_) => const DeviceSetupPage()),
                    ),
                  ),
                  const SizedBox(height: 12),
                  Container(
                    padding: const EdgeInsets.fromLTRB(16, 15, 16, 14),
                    decoration: BoxDecoration(
                      color: Colors.white,
                      borderRadius: BorderRadius.circular(19),
                    ),
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: [
                        const Text(
                          'Already have an account?',
                          style: TextStyle(
                            color: ink,
                            fontWeight: FontWeight.w700,
                            fontSize: 13,
                          ),
                        ),
                        const SizedBox(height: 8),
                        Row(
                          children: [
                            Expanded(
                              child: OutlinedButton(
                                onPressed: () => _showAccountNotice(context),
                                child: const Text('Log in'),
                              ),
                            ),
                            const SizedBox(width: 10),
                            Expanded(
                              child: OutlinedButton(
                                onPressed: () => _showAccountNotice(context),
                                child: const Text('Sign up'),
                              ),
                            ),
                          ],
                        ),
                        const Center(
                          child: Text(
                            'Account features are not active yet',
                            style: TextStyle(color: muted, fontSize: 10),
                          ),
                        ),
                      ],
                    ),
                  ),
                ],
              ),
            ),
          ),
        ),
      );
}

class DeviceSetupPage extends StatelessWidget {
  const DeviceSetupPage({super.key});

  @override
  Widget build(BuildContext context) => Scaffold(
        appBar: AppBar(
          backgroundColor: paper,
          leading: IconButton(
            onPressed: () => Navigator.pop(context),
            icon: const Icon(Icons.arrow_back_rounded, color: ink),
          ),
          title: const Text(
            'DEVICE SETUP',
            style: TextStyle(
              color: muted,
              fontSize: 11,
              fontWeight: FontWeight.w800,
              letterSpacing: 1.4,
            ),
          ),
          centerTitle: true,
        ),
        body: SafeArea(
          top: false,
          child: Center(
            child: ConstrainedBox(
              constraints: const BoxConstraints(maxWidth: 520),
              child: ListView(
                padding: const EdgeInsets.fromLTRB(23, 18, 23, 28),
                children: [
                  Container(
                    width: 58,
                    height: 58,
                    decoration: BoxDecoration(
                      color: const Color(0xFFE1EEDD),
                      borderRadius: BorderRadius.circular(19),
                    ),
                    child:
                        const Icon(Icons.router_rounded, color: ink, size: 29),
                  ),
                  const SizedBox(height: 18),
                  const Text(
                    'Get ready to\nconnect your plug',
                    style: TextStyle(
                      color: ink,
                      fontSize: 30,
                      height: 1.1,
                      fontWeight: FontWeight.w800,
                      letterSpacing: -.8,
                    ),
                  ),
                  const SizedBox(height: 9),
                  const Text(
                    'Prepare your smart plug and Wi-Fi details for setup.',
                    style: TextStyle(color: muted, fontSize: 13, height: 1.45),
                  ),
                  const SizedBox(height: 22),
                  const _SetupRequirement(
                    number: '01',
                    icon: Icons.power_rounded,
                    title: 'Have the smart plug ready',
                    description:
                        'The device needs to be powered on and running its firmware.',
                  ),
                  const SizedBox(height: 11),
                  const _SetupRequirement(
                    number: '02',
                    icon: Icons.wifi_rounded,
                    title: 'Know your Wi-Fi details',
                    description:
                        'Keep your network name and password available. The supported Wi-Fi band depends on the final hardware.',
                  ),
                  const SizedBox(height: 11),
                  const _SetupRequirement(
                    number: '03',
                    icon: Icons.phone_android_rounded,
                    title: 'Keep your phone nearby',
                    description:
                        'The final pairing steps depend on how the ESP32 firmware shares readings with the app.',
                  ),
                  const SizedBox(height: 16),
                  Container(
                    padding: const EdgeInsets.all(14),
                    decoration: BoxDecoration(
                      color: const Color(0xFFFFF0D9),
                      borderRadius: BorderRadius.circular(16),
                    ),
                    child: const Row(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: [
                        Icon(
                          Icons.info_outline_rounded,
                          color: Color(0xFF80632B),
                          size: 18,
                        ),
                        SizedBox(width: 9),
                        Expanded(
                          child: Text(
                            'No device is available to connect yet. Device setup will be ready when the project hardware is available.',
                            style: TextStyle(
                              color: Color(0xFF6F634D),
                              fontSize: 11,
                              height: 1.45,
                            ),
                          ),
                        ),
                      ],
                    ),
                  ),
                  const SizedBox(height: 20),
                  SizedBox(
                    height: 52,
                    child: FilledButton(
                      onPressed: () => Navigator.pop(context),
                      style: FilledButton.styleFrom(
                        backgroundColor: ink,
                        foregroundColor: Colors.white,
                        shape: RoundedRectangleBorder(
                          borderRadius: BorderRadius.circular(16),
                        ),
                      ),
                      child: const Text(
                        'Back to options',
                        style: TextStyle(fontWeight: FontWeight.w800),
                      ),
                    ),
                  ),
                  const SizedBox(height: 9),
                  TextButton(
                    onPressed: () => Navigator.pushReplacement(
                      context,
                      MaterialPageRoute(builder: (_) => const DashboardShell()),
                    ),
                    child: const Text(
                      'Explore the demo instead',
                      style: TextStyle(
                        color: Color(0xFF52705D),
                        fontWeight: FontWeight.w700,
                      ),
                    ),
                  ),
                ],
              ),
            ),
          ),
        ),
      );
}

class _StartOptionCard extends StatelessWidget {
  const _StartOptionCard({
    required this.icon,
    required this.title,
    required this.subtitle,
    required this.tint,
    required this.onTap,
  });
  final IconData icon;
  final String title;
  final String subtitle;
  final Color tint;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) => Material(
        color: Colors.white,
        borderRadius: BorderRadius.circular(19),
        child: InkWell(
          onTap: onTap,
          borderRadius: BorderRadius.circular(19),
          child: Padding(
            padding: const EdgeInsets.all(15),
            child: Row(
              children: [
                Container(
                  width: 43,
                  height: 43,
                  decoration: BoxDecoration(
                    color: tint,
                    borderRadius: BorderRadius.circular(14),
                  ),
                  child: Icon(icon, color: ink, size: 22),
                ),
                const SizedBox(width: 12),
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Text(
                        title,
                        style: const TextStyle(
                          color: ink,
                          fontWeight: FontWeight.w800,
                          fontSize: 13,
                        ),
                      ),
                      const SizedBox(height: 4),
                      Text(
                        subtitle,
                        style: const TextStyle(
                          color: muted,
                          fontSize: 10,
                          height: 1.4,
                        ),
                      ),
                    ],
                  ),
                ),
                const Icon(Icons.chevron_right_rounded, color: muted),
              ],
            ),
          ),
        ),
      );
}

class _SetupRequirement extends StatelessWidget {
  const _SetupRequirement({
    required this.number,
    required this.icon,
    required this.title,
    required this.description,
  });
  final String number;
  final IconData icon;
  final String title;
  final String description;

  @override
  Widget build(BuildContext context) => Container(
        padding: const EdgeInsets.all(14),
        decoration: BoxDecoration(
          color: Colors.white,
          borderRadius: BorderRadius.circular(17),
        ),
        child: Row(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Container(
              width: 38,
              height: 38,
              decoration: BoxDecoration(
                color: const Color(0xFFF0F2EA),
                borderRadius: BorderRadius.circular(12),
              ),
              child: Icon(icon, color: ink, size: 19),
            ),
            const SizedBox(width: 11),
            Expanded(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Text(
                    '$number  $title',
                    style: const TextStyle(
                      color: ink,
                      fontWeight: FontWeight.w800,
                      fontSize: 12,
                    ),
                  ),
                  const SizedBox(height: 4),
                  Text(
                    description,
                    style: const TextStyle(
                        color: muted, fontSize: 10, height: 1.4),
                  ),
                ],
              ),
            ),
          ],
        ),
      );
}

class Appliance {
  const Appliance(
    this.name,
    this.room,
    this.icon,
    this.power,
    this.energy,
    this.color,
    this.status,
  );
  final String name;
  final String room;
  final IconData icon;
  final double power;
  final double energy;
  final Color color;
  final String status;
}

const appliances = <Appliance>[
  Appliance(
    'Air conditioner',
    'Living room',
    Icons.ac_unit_rounded,
    820,
    3.42,
    Color(0xFFDCE9FF),
    'Running',
  ),
  Appliance(
    'Refrigerator',
    'Kitchen',
    Icons.kitchen_rounded,
    146,
    1.18,
    Color(0xFFE8E3FF),
    'Running',
  ),
  Appliance(
    'Desk lamp',
    'Bedroom',
    Icons.lightbulb_outline_rounded,
    12,
    0.08,
    Color(0xFFFFE9C8),
    'Standby',
  ),
  Appliance(
    'Television',
    'Living room',
    Icons.tv_rounded,
    95,
    0.46,
    Color(0xFFDDF2EF),
    'Running',
  ),
  Appliance(
    'Washing machine',
    'Utility room',
    Icons.local_laundry_service_rounded,
    540,
    0.72,
    Color(0xFFFFE1DF),
    'Standby',
  ),
];

class _ApplianceNameDialog extends StatefulWidget {
  const _ApplianceNameDialog(
      {required this.initialName, required this.isAdding});

  final String initialName;
  final bool isAdding;

  @override
  State<_ApplianceNameDialog> createState() => _ApplianceNameDialogState();
}

class _ApplianceNameDialogState extends State<_ApplianceNameDialog> {
  late final TextEditingController _controller;

  @override
  void initState() {
    super.initState();
    _controller = TextEditingController(text: widget.initialName);
  }

  void _submit() {
    final value = _controller.text.trim();
    if (value.isEmpty) return;
    FocusScope.of(context).unfocus();
    Navigator.of(context).pop(value);
  }

  @override
  Widget build(BuildContext context) => AlertDialog(
        title:
            Text(widget.isAdding ? 'Add an appliance' : 'Name this appliance'),
        content: TextField(
          controller: _controller,
          autofocus: true,
          textCapitalization: TextCapitalization.words,
          textInputAction: TextInputAction.done,
          decoration: const InputDecoration(
            labelText: 'Appliance name',
            hintText: 'e.g. Desk fan',
            prefixIcon: Icon(Icons.power_rounded),
          ),
          onSubmitted: (_) => _submit(),
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(context).pop(),
            child: const Text('Cancel'),
          ),
          FilledButton(
            onPressed: _submit,
            child: Text(widget.isAdding ? 'Add appliance' : 'Save name'),
          ),
        ],
      );

  @override
  void dispose() {
    _controller.dispose();
    super.dispose();
  }
}

class DashboardShell extends StatefulWidget {
  const DashboardShell({super.key, this.autoConnect = false});
  final bool autoConnect;
  @override
  State<DashboardShell> createState() => _DashboardShellState();
}

class _DashboardShellState extends State<DashboardShell> {
  static const String _wokwiHistoryKey = 'voltiq_wokwi_reading_history_v1';
  static const String _hardwareApplianceNamesKey =
      'voltiq_hardware_appliance_names_v1';
  static const int _maxWokwiHistoryRecords = 5000;

  int selectedTab = 0;
  bool weekly = false;
  String chartMetric = 'Energy';
  int selectedChartIndex = 0;
  final double _phase = math.Random().nextDouble() * math.pi * 2;
  late final List<DemoReading> history =
      widget.autoConnect ? <DemoReading>[] : _makeDemoHistory();
  late final Timer timer;
  WebSocketChannel? _channel;
  StreamSubscription<dynamic>? _socketSubscription;
  DemoReading? _backendReading;
  final List<DemoReading> _wokwiHistory = [];
  final List<DemoReading> _backendHistory = [];
  final List<String> _hardwareApplianceNames = ['Smart plug 1'];
  bool _hardwareMode = false;
  bool _connected = false;
  bool _connecting = false;
  String _connectionMessage = 'Not connected';
  String _sourceLabel = 'No device data';
  String _host = '127.0.0.1';
  String _port = '8765';
  final TextEditingController _hostInput = TextEditingController(
    text: '127.0.0.1',
  );
  final TextEditingController _portInput = TextEditingController(text: '8765');

  List<Appliance> get _visibleAppliances {
    if (!_hardwareMode) return appliances;
    final reading = _backendReading;
    return List<Appliance>.generate(_hardwareApplianceNames.length, (index) {
      final hasReading = index == 0 && reading != null;
      return Appliance(
        _hardwareApplianceNames[index],
        'Switch ${index + 1}',
        Icons.power_rounded,
        hasReading ? reading.power : 0,
        hasReading ? reading.energy : 0,
        const Color(0xFFE7F2DD),
        hasReading ? 'Live' : 'Waiting for switch',
      );
    });
  }

  Future<void> _loadHardwareApplianceNames() async {
    try {
      final prefs = await SharedPreferences.getInstance();
      final stored = prefs.getStringList(_hardwareApplianceNamesKey);
      if (stored == null || stored.isEmpty || !mounted) return;
      setState(() {
        _hardwareApplianceNames
          ..clear()
          ..addAll(
            stored.map((name) => name.trim()).where((name) => name.isNotEmpty),
          );
        if (_hardwareApplianceNames.isEmpty) {
          _hardwareApplianceNames.add('Smart plug 1');
        }
      });
    } catch (_) {
      // Keep the default switch name if browser storage is unavailable.
    }
  }

  Future<void> _saveHardwareApplianceNames() async {
    try {
      final prefs = await SharedPreferences.getInstance();
      await prefs.setStringList(
        _hardwareApplianceNamesKey,
        _hardwareApplianceNames,
      );
    } catch (_) {
      // The current session still works if browser storage is unavailable.
    }
  }

  Future<void> _editApplianceName(BuildContext context, int index) async {
    final isAdding = index >= _hardwareApplianceNames.length;
    final name = await showDialog<String>(
      context: context,
      builder: (_) => _ApplianceNameDialog(
        initialName: isAdding ? '' : _hardwareApplianceNames[index],
        isAdding: isAdding,
      ),
    );
    if (name == null || !mounted) return;
    setState(() {
      if (index < _hardwareApplianceNames.length) {
        _hardwareApplianceNames[index] = name;
      } else {
        _hardwareApplianceNames.add(name);
      }
    });
    await _saveHardwareApplianceNames();
  }

  static const double tariffPerKwh = 8;
  static const List<double> _weeklyDayFactors = [
    0.82,
    0.92,
    1.04,
    0.87,
    1.15,
    1.32,
    0.88,
  ];

  DemoReading get liveReading {
    if (_backendReading != null) return _backendReading!;
    if (widget.autoConnect) {
      return DemoReading(
        time: DateTime.now(),
        voltage: 0,
        current: 0,
        power: 0,
        energy: 0,
      );
    }
    final now = DateTime.now();
    final seconds = now.hour * 3600 + now.minute * 60 + now.second;
    final index = (seconds ~/ 10).clamp(0, history.length - 1);
    final base = history[index];
    final voltage =
        (base.voltage + 1.3 * math.sin(now.millisecondsSinceEpoch / 4500))
            .clamp(180.0, 260.0)
            .toDouble();
    final current =
        (base.current + 0.018 * math.sin(now.millisecondsSinceEpoch / 1700))
            .clamp(0.0, 0.5)
            .toDouble();
    final power = voltage * current * 0.9;
    return DemoReading(
      time: now,
      voltage: voltage,
      current: current,
      power: power,
      energy: base.energy,
      powerFactor: 0.91,
      frequency: 50.0 + 0.03 * math.sin(now.millisecondsSinceEpoch / 3000),
    );
  }

  List<DemoReading> get _applianceTrendReadings {
    if (widget.autoConnect) return _backendHistory;
    if (_backendHistory.isNotEmpty) return _backendHistory;
    if (_wokwiHistory.isNotEmpty) return _wokwiHistory;
    return history;
  }

  String get _chartSourceLabel {
    if (widget.autoConnect && _backendHistory.isEmpty) {
      return 'Waiting for Wokwi readings';
    }
    if (_connected || _backendHistory.isNotEmpty) return _sourceLabel;
    if (_wokwiHistory.isNotEmpty) return 'Saved Wokwi session';
    return 'Demo preview';
  }

  double _applianceShare(Appliance appliance) {
    if (_hardwareMode) return appliance.status == 'Live' ? 1 : 0;
    final total = appliances.fold<double>(0, (sum, item) => sum + item.energy);
    return total == 0 ? 1 / appliances.length : appliance.energy / total;
  }

  List<ApplianceChartPoint> _appliancePoints(
    Appliance appliance, {
    int limit = 32,
  }) {
    final readings = _applianceTrendReadings;
    final start = readings.length > limit ? readings.length - limit : 0;
    final share = _applianceShare(appliance);
    return readings
        .skip(start)
        .map(
          (reading) => ApplianceChartPoint(
            time: reading.time,
            watts: reading.power * share,
          ),
        )
        .toList(growable: false);
  }

  Future<void> _loadConnectionSettings() async {
    try {
      final prefs = await SharedPreferences.getInstance();
      _host = prefs.getString('voltiq_host') ?? '127.0.0.1';
      _port = prefs.getString('voltiq_port') ?? '8765';
      _hostInput.text = _host;
      _portInput.text = _port;
    } catch (_) {}
  }

  Future<void> _showConnectionDialog() async {
    await _loadConnectionSettings();
    if (!mounted) return;
    final hostController = TextEditingController(text: _hostInput.text);
    final portController = TextEditingController(text: _portInput.text);
    final result = await showDialog<bool>(
      context: context,
      builder: (dialogContext) => AlertDialog(
        title: const Text('Connect to VoltIQ'),
        content: SizedBox(
          width: 360,
          child: Column(
            mainAxisSize: MainAxisSize.min,
            children: [
              TextField(
                controller: hostController,
                decoration: const InputDecoration(
                  labelText: 'Backend IP / host',
                  hintText: '127.0.0.1',
                  border: OutlineInputBorder(),
                ),
                autocorrect: false,
              ),
              const SizedBox(height: 12),
              TextField(
                controller: portController,
                decoration: const InputDecoration(
                  labelText: 'WebSocket port',
                  hintText: '8765',
                  border: OutlineInputBorder(),
                ),
                keyboardType: TextInputType.number,
              ),
              const SizedBox(height: 12),
              const Text(
                'On this computer, use 127.0.0.1 and port 8765. For Wokwi, run the backend with --source bridge plus voltiq-bridge. Open firmware/wokwi in VS Code, start the simulator, then turn its voltage and current knobs.',
                style: TextStyle(fontSize: 12, color: muted, height: 1.4),
              ),
            ],
          ),
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.pop(dialogContext, false),
            child: const Text('Cancel'),
          ),
          FilledButton(
            onPressed: () => Navigator.pop(dialogContext, true),
            child: const Text('Connect'),
          ),
        ],
      ),
    );
    if (result == true && mounted) {
      final host = hostController.text.trim();
      final port = int.tryParse(portController.text.trim());
      if (host.isEmpty || port == null || port < 1 || port > 65535) {
        ScaffoldMessenger.of(context).showSnackBar(
          const SnackBar(
            content: Text('Enter a valid host and port (1–65535).'),
          ),
        );
      } else {
        _host = host;
        _port = '$port';
        _hostInput.text = _host;
        _portInput.text = _port;
        try {
          final prefs = await SharedPreferences.getInstance();
          await prefs.setString('voltiq_host', _host);
          await prefs.setString('voltiq_port', _port);
        } catch (_) {}
        await _connectToBackend();
      }
    }
    hostController.dispose();
    portController.dispose();
  }

  Future<void> _connectToBackend() async {
    await _closeSocket();
    if (!mounted) return;
    setState(() {
      _connecting = true;
      _connected = false;
      _connectionMessage = 'Connecting…';
      _backendReading = null;
    });
    try {
      final channel = WebSocketChannel.connect(
        Uri(scheme: 'ws', host: _host, port: int.parse(_port)),
      );
      _channel = channel;
      await channel.ready.timeout(const Duration(seconds: 6));
      if (!mounted) {
        await channel.sink.close();
        return;
      }
      setState(() {
        _connecting = false;
        _connected = true;
        _connectionMessage = 'Connected · waiting for readings';
      });
      _socketSubscription = channel.stream.listen(
        _handleBackendFrame,
        onError: (Object error) {
          if (mounted)
            setState(() {
              _connected = false;
              _connecting = false;
              _connectionMessage = 'Connection error: $error';
            });
        },
        onDone: () {
          if (mounted)
            setState(() {
              _connected = false;
              _connecting = false;
              _connectionMessage = 'Backend disconnected';
            });
        },
        cancelOnError: true,
      );
    } catch (error) {
      if (mounted)
        setState(() {
          _connecting = false;
          _connected = false;
          _connectionMessage = 'Could not connect: ${error.toString()}';
        });
      if (mounted) {
        ScaffoldMessenger.of(context)
            .showSnackBar(SnackBar(content: Text(_connectionMessage)));
      }
    }
  }

  void _handleBackendFrame(dynamic frame) {
    try {
      final decoded = jsonDecode(frame.toString());
      if (decoded is! Map<String, dynamic>)
        throw const FormatException('Expected a JSON object');
      double number(String key) {
        final value = decoded[key];
        if (value is! num || !value.toDouble().isFinite)
          throw FormatException('Invalid $key');
        return value.toDouble();
      }

      final simulated = decoded['simulated'];
      if (simulated is! bool)
        throw const FormatException('Invalid simulated flag');
      final source = decoded['source'];
      final sourceKind = source is Map ? source['kind'] : null;
      final isPlugFeed =
          sourceKind == 'wokwi' || sourceKind == 'pzem' || !simulated;
      var label = simulated ? 'SIMULATED DATA' : 'LIVE HARDWARE';
      if (source is Map && source['label'] is String)
        label = source['label'] as String;
      final timestampMs = decoded['timestampMs'];
      final reading = DemoReading(
        time: timestampMs is num
            ? DateTime.fromMillisecondsSinceEpoch(timestampMs.toInt())
            : DateTime.now(),
        voltage: number('voltage'),
        current: number('current'),
        power: number('power'),
        energy: number('energy') / 1000.0,
        powerFactor: number('powerFactor'),
        frequency: number('frequency'),
      );
      if (mounted)
        setState(() {
          _backendReading = reading;
          _hardwareMode = isPlugFeed;
          _backendHistory.add(reading);
          if (_backendHistory.length > _maxWokwiHistoryRecords) {
            _backendHistory.removeRange(
              0,
              _backendHistory.length - _maxWokwiHistoryRecords,
            );
          }
          _connected = true;
          _connecting = false;
          _sourceLabel = label;
          _connectionMessage = 'Connected · $label';
          if (source is Map && source['kind'] == 'wokwi') {
            _wokwiHistory.add(reading);
            if (_wokwiHistory.length > _maxWokwiHistoryRecords) {
              _wokwiHistory.removeRange(
                0,
                _wokwiHistory.length - _maxWokwiHistoryRecords,
              );
            }
            unawaited(_saveWokwiHistory());
          }
        });
    } catch (error) {
      if (mounted)
        setState(() {
          _connectionMessage = 'Ignoring invalid backend frame: $error';
        });
    }
  }

  Future<void> _loadWokwiHistory() async {
    try {
      final prefs = await SharedPreferences.getInstance();
      final stored = prefs.getString(_wokwiHistoryKey);
      if (stored == null) return;
      final decoded = jsonDecode(stored);
      if (decoded is! List) return;

      final loaded = <DemoReading>[];
      for (final item in decoded) {
        if (item is! Map) continue;
        final timeMs = item['timeMs'];
        final voltage = item['voltage'];
        final current = item['current'];
        final power = item['power'];
        final energy = item['energy'];
        final powerFactor = item['powerFactor'];
        final frequency = item['frequency'];
        if (timeMs is! num ||
            voltage is! num ||
            current is! num ||
            power is! num ||
            energy is! num ||
            powerFactor is! num ||
            frequency is! num ||
            !voltage.toDouble().isFinite ||
            !current.toDouble().isFinite ||
            !power.toDouble().isFinite ||
            !energy.toDouble().isFinite ||
            !powerFactor.toDouble().isFinite ||
            !frequency.toDouble().isFinite) {
          continue;
        }
        loaded.add(
          DemoReading(
            time: DateTime.fromMillisecondsSinceEpoch(timeMs.toInt()),
            voltage: voltage.toDouble(),
            current: current.toDouble(),
            power: power.toDouble(),
            energy: energy.toDouble(),
            powerFactor: powerFactor.toDouble(),
            frequency: frequency.toDouble(),
          ),
        );
      }
      loaded.sort((a, b) => a.time.compareTo(b.time));
      if (loaded.length > _maxWokwiHistoryRecords) {
        loaded.removeRange(0, loaded.length - _maxWokwiHistoryRecords);
      }
      if (mounted && loaded.isNotEmpty) {
        setState(() => _wokwiHistory.addAll(loaded));
      }
    } catch (_) {
      // A damaged local history should not prevent the dashboard from opening.
    }
  }

  Future<void> _saveWokwiHistory() async {
    try {
      final prefs = await SharedPreferences.getInstance();
      final stored = _wokwiHistory
          .map(
            (reading) => {
              'timeMs': reading.time.millisecondsSinceEpoch,
              'voltage': reading.voltage,
              'current': reading.current,
              'power': reading.power,
              'energy': reading.energy,
              'powerFactor': reading.powerFactor,
              'frequency': reading.frequency,
            },
          )
          .toList(growable: false);
      await prefs.setString(_wokwiHistoryKey, jsonEncode(stored));
    } catch (_) {
      // Keep the live dashboard usable even if browser storage is unavailable.
    }
  }

  Future<void> _disconnectBackend() async {
    await _closeSocket();
    if (mounted)
      setState(() {
        _connected = false;
        _connecting = false;
        _backendReading = null;
        _hardwareMode = false;
        _connectionMessage = 'Not connected · demo readings shown';
        _sourceLabel = 'No device data';
      });
  }

  Future<void> _closeSocket() async {
    await _socketSubscription?.cancel();
    _socketSubscription = null;
    final channel = _channel;
    _channel = null;
    try {
      await channel?.sink.close();
    } catch (_) {}
  }

  List<DemoReading> _makeDemoHistory() {
    const intervalSeconds = 10;
    const sampleCount = 24 * 60 * 60 ~/ intervalSeconds;
    final now = DateTime.now();
    final start = DateTime(now.year, now.month, now.day);
    var cumulativeEnergy = 0.0;
    return List<DemoReading>.generate(sampleCount, (index) {
      final hour = index * intervalSeconds / 3600;
      final voltage = (220 +
              17 * math.sin(index / 310 + _phase) +
              4 * math.sin(index / 19 + _phase))
          .clamp(180.0, 260.0)
          .toDouble();
      final current = (0.08 +
              0.27 *
                  (0.5 + 0.5 * math.sin((hour - 7) * math.pi / 12 + _phase)) +
              0.035 * math.sin(index / 37 + _phase))
          .clamp(0.0, 0.5)
          .toDouble();
      final power = voltage * current * 0.9;
      cumulativeEnergy += power * intervalSeconds / 3600000;
      return DemoReading(
        time: start.add(Duration(seconds: index * intervalSeconds)),
        voltage: voltage,
        current: current,
        power: power,
        energy: cumulativeEnergy,
        powerFactor: 0.91,
        frequency: 50.0 + 0.03 * math.sin(index / 27),
      );
    });
  }

  List<ChartSample> _chartSamples() {
    final sourceReadings = widget.autoConnect ? _backendHistory : history;
    final dailyEnergy =
        sourceReadings.isEmpty ? 0.0 : sourceReadings.last.energy;
    final divisor = sourceReadings.isEmpty ? 1 : sourceReadings.length;
    final averageVoltage = sourceReadings.fold<double>(
          0,
          (sum, reading) => sum + reading.voltage,
        ) /
        divisor;
    final averageCurrent = sourceReadings.fold<double>(
          0,
          (sum, reading) => sum + reading.current,
        ) /
        divisor;
    final averagePower =
        sourceReadings.fold<double>(0, (sum, reading) => sum + reading.power) /
            divisor;

    if (weekly) {
      final now = DateTime.now();
      return List<ChartSample>.generate(7, (index) {
        final day = DateTime(
          now.year,
          now.month,
          now.day,
        ).subtract(Duration(days: 6 - index));
        final factor = _weeklyDayFactors[index];
        final energy = dailyEnergy * factor;
        return ChartSample(
          label: const [
            'Mon',
            'Tue',
            'Wed',
            'Thu',
            'Fri',
            'Sat',
            'Sun',
          ][day.weekday - 1],
          energy: energy,
          cost: energy * tariffPerKwh,
          power: averagePower * factor,
          voltage: averageVoltage,
          current: averageCurrent * factor,
        );
      });
    }

    return List<ChartSample>.generate(24, (hour) {
      final readings = sourceReadings.where(
        (reading) => reading.time.hour == hour,
      );
      var count = 0;
      var power = 0.0;
      var voltage = 0.0;
      var current = 0.0;
      var energy = 0.0;
      for (final reading in readings) {
        count++;
        power += reading.power;
        voltage += reading.voltage;
        current += reading.current;
        energy += reading.power * 10 / 3600000;
      }
      final divisor = count == 0 ? 1 : count;
      return ChartSample(
        label: '${hour.toString().padLeft(2, '0')}:00',
        energy: energy,
        cost: energy * tariffPerKwh,
        power: power / divisor,
        voltage: voltage / divisor,
        current: current / divisor,
      );
    });
  }

  double _chartValue(ChartSample sample) => switch (chartMetric) {
        'Cost' => sample.cost,
        'Power' => sample.power,
        _ => sample.energy,
      };

  @override
  void initState() {
    super.initState();
    if (widget.autoConnect) {
      _hardwareMode = true;
      unawaited(_connectOnLaunch());
    } else {
      _loadConnectionSettings();
    }
    _loadWokwiHistory();
    _loadHardwareApplianceNames();
    timer = Timer.periodic(const Duration(seconds: 1), (_) {
      if (mounted) setState(() {});
    });
  }

  Future<void> _connectOnLaunch() async {
    _host = '127.0.0.1';
    _port = '8765';
    _hostInput.text = _host;
    _portInput.text = _port;
    if (mounted) await _connectToBackend();
  }

  @override
  void dispose() {
    timer.cancel();
    _socketSubscription?.cancel();
    _channel?.sink.close();
    _hostInput.dispose();
    _portInput.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final pages = [
      _overview(),
      _appliancesPage(),
      _historyPage(),
      _insightsPage(),
    ];
    return Scaffold(
      body: SafeArea(child: pages[selectedTab]),
      bottomNavigationBar: NavigationBar(
        height: 72,
        backgroundColor: Colors.white,
        indicatorColor: const Color(0xFFE8F2DF),
        selectedIndex: selectedTab,
        onDestinationSelected: (i) => setState(() => selectedTab = i),
        destinations: const [
          NavigationDestination(
            icon: Icon(Icons.grid_view_rounded),
            label: 'Home',
          ),
          NavigationDestination(
            icon: Icon(Icons.electrical_services_rounded),
            label: 'Appliances',
          ),
          NavigationDestination(
            icon: Icon(Icons.notifications_active_outlined),
            label: 'Alerts',
          ),
          NavigationDestination(
            icon: Icon(Icons.insights_rounded),
            label: 'Insights',
          ),
        ],
      ),
    );
  }

  Widget _overview() {
    final reading = liveReading;
    final dailyEnergy = widget.autoConnect
        ? (_backendReading?.energy ?? 0.0)
        : history.last.energy;
    return CustomScrollView(
      physics: const BouncingScrollPhysics(),
      slivers: [
        SliverPadding(
          padding: const EdgeInsets.fromLTRB(22, 14, 22, 28),
          sliver: SliverList.list(
            children: [
              _topBar(),
              const SizedBox(height: 24),
              _demoBanner(),
              const SizedBox(height: 18),
              _heroCard(reading),
              const SizedBox(height: 24),
              _sectionHeader(
                'Today at a glance',
                'Alerts',
                () => setState(() => selectedTab = 2),
              ),
              const SizedBox(height: 12),
              Row(
                children: [
                  Expanded(
                    child: _metricCard(
                      _backendReading == null
                          ? (widget.autoConnect
                              ? 'Energy so far'
                              : 'Energy used')
                          : 'Energy total',
                      (_backendReading == null ? dailyEnergy : reading.energy)
                          .toStringAsFixed(2),
                      'kWh',
                      Icons.bolt_rounded,
                      const Color(0xFFE7F2DD),
                    ),
                  ),
                  const SizedBox(width: 11),
                  Expanded(
                    child: _metricCard(
                      _backendReading == null
                          ? (widget.autoConnect
                              ? 'Est. cost so far'
                              : 'Est. cost')
                          : 'Est. total cost',
                      '₹${((_backendReading == null ? dailyEnergy : reading.energy) * tariffPerKwh).toStringAsFixed(2)}',
                      'today',
                      Icons.currency_rupee_rounded,
                      const Color(0xFFFFEBD4),
                    ),
                  ),
                ],
              ),
              const SizedBox(height: 24),
              _sectionHeader(
                'Appliance usage',
                'Compare',
                () => setState(() => selectedTab = 1),
              ),
              const SizedBox(height: 4),
              ..._visibleAppliances.asMap().entries.map(
                    (entry) => _applianceTile(entry.value, entry.key),
                  ),
              const SizedBox(height: 12),
              _hardwareMode
                  ? _infoCard(
                      Icons.add_link_rounded,
                      const Color(0xFFE7F2DD),
                      'Add a switch',
                      'Use Add appliance to name another switch when you connect it.',
                    )
                  : _insightCard(),
              const SizedBox(height: 12),
              Center(
                child: Text(
                  _backendReading != null
                      ? 'Incoming readings from $_sourceLabel · per-appliance splits are estimates'
                      : (widget.autoConnect
                          ? 'Start Wokwi to receive changing readings. The app is waiting for the simulator.'
                          : 'Demo values for interface preview only'),
                  style: TextStyle(color: muted, fontSize: 11),
                ),
              ),
            ],
          ),
        ),
      ],
    );
  }

  Widget _topBar() => Row(
        children: [
          Container(
            width: 44,
            height: 44,
            decoration: BoxDecoration(
              color: ink,
              borderRadius: BorderRadius.circular(15),
            ),
            child: const Icon(Icons.bolt_rounded, color: green, size: 27),
          ),
          const SizedBox(width: 11),
          const Expanded(
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Text(
                  'VOLTIQ',
                  style: TextStyle(
                    fontSize: 11,
                    fontWeight: FontWeight.w800,
                    letterSpacing: 1.6,
                    color: muted,
                  ),
                ),
                SizedBox(height: 2),
                Text(
                  'Good morning, User',
                  style: TextStyle(
                    fontSize: 17,
                    fontWeight: FontWeight.w700,
                    color: ink,
                  ),
                ),
              ],
            ),
          ),
          IconButton.filledTonal(
            tooltip:
                _connected ? 'Disconnect from backend' : 'Connect to backend',
            onPressed: _connected ? _disconnectBackend : _showConnectionDialog,
            style: IconButton.styleFrom(
              backgroundColor:
                  _connected ? const Color(0xFFE1EEDD) : Colors.white,
              foregroundColor: ink,
            ),
            icon: Icon(
              _connecting
                  ? Icons.sync_rounded
                  : (_connected ? Icons.wifi_rounded : Icons.wifi_off_rounded),
            ),
          ),
          const SizedBox(width: 5),
          IconButton.filledTonal(
            onPressed: () => _showInfo(context),
            style: IconButton.styleFrom(
              backgroundColor: Colors.white,
              foregroundColor: ink,
            ),
            icon: const Icon(Icons.more_horiz_rounded),
          ),
        ],
      );

  Widget _demoBanner() => Container(
        padding: const EdgeInsets.symmetric(horizontal: 13, vertical: 10),
        decoration: BoxDecoration(
          color: _connected ? const Color(0xFFE1EEDD) : const Color(0xFFE9EFDF),
          borderRadius: BorderRadius.circular(14),
        ),
        child: Row(
          children: [
            Icon(
              _connected ? Icons.wifi_rounded : Icons.science_outlined,
              size: 17,
              color: const Color(0xFF42613B),
            ),
            const SizedBox(width: 8),
            Expanded(
              child: Text(
                _connected && _backendReading != null
                    ? 'CONNECTED  ·  $_sourceLabel'
                    : (_connecting
                        ? 'CONNECTING TO VOLTIQ BACKEND…'
                        : (widget.autoConnect
                            ? 'WAITING FOR WOKWI SIMULATOR DATA'
                            : 'DEMO MODE  ·  Simulated data')),
                maxLines: 2,
                overflow: TextOverflow.ellipsis,
                style: const TextStyle(
                  fontWeight: FontWeight.w800,
                  letterSpacing: .35,
                  fontSize: 10,
                  color: Color(0xFF42613B),
                ),
              ),
            ),
            Container(
              width: 7,
              height: 7,
              decoration: BoxDecoration(
                color: _connected
                    ? const Color(0xFF238636)
                    : const Color(0xFF76A94F),
                shape: BoxShape.circle,
              ),
            ),
          ],
        ),
      );

  Widget _heroCard(DemoReading reading) => Container(
        padding: const EdgeInsets.fromLTRB(20, 19, 20, 18),
        decoration: BoxDecoration(
          color: ink,
          borderRadius: BorderRadius.circular(27),
        ),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Row(
              children: [
                Expanded(
                  child: Text(
                    _backendReading != null
                        ? 'Smart plug · incoming readings'
                        : (widget.autoConnect
                            ? 'Waiting for Wokwi readings'
                            : 'Whole home · demo preview'),
                    style: TextStyle(
                      color: Color(0xFFB7C1BA),
                      fontSize: 12,
                      fontWeight: FontWeight.w500,
                    ),
                  ),
                ),
                Container(
                  padding:
                      const EdgeInsets.symmetric(horizontal: 9, vertical: 6),
                  decoration: BoxDecoration(
                    color: const Color(0xFF263B32),
                    borderRadius: BorderRadius.circular(10),
                  ),
                  child: Row(
                    children: [
                      Icon(Icons.wifi_rounded, size: 13, color: green),
                      SizedBox(width: 5),
                      Text(
                        _backendReading != null
                            ? 'CONNECTED'
                            : (widget.autoConnect ? 'WAITING' : 'PREVIEW'),
                        style: TextStyle(
                          fontSize: 9,
                          color: green,
                          fontWeight: FontWeight.w800,
                          letterSpacing: .7,
                        ),
                      ),
                    ],
                  ),
                ),
              ],
            ),
            const SizedBox(height: 14),
            Row(
              crossAxisAlignment: CrossAxisAlignment.end,
              children: [
                Text(
                  (reading.power / 1000).toStringAsFixed(2),
                  style: const TextStyle(
                    fontSize: 48,
                    height: 1,
                    fontWeight: FontWeight.w700,
                    color: Colors.white,
                    letterSpacing: -2,
                  ),
                ),
                const Padding(
                  padding: EdgeInsets.only(left: 8, bottom: 6),
                  child: Text(
                    'kW',
                    style: TextStyle(
                      color: green,
                      fontSize: 18,
                      fontWeight: FontWeight.w700,
                    ),
                  ),
                ),
                const Spacer(),
                const Icon(Icons.trending_up_rounded, color: green, size: 19),
                const SizedBox(width: 4),
                Padding(
                  padding: EdgeInsets.only(bottom: 3),
                  child: Text(
                    _backendReading != null
                        ? 'Wokwi reading'
                        : (widget.autoConnect
                            ? 'Waiting for data'
                            : 'Demo sample'),
                    style: TextStyle(color: Color(0xFFB7C1BA), fontSize: 11),
                  ),
                ),
              ],
            ),
            const SizedBox(height: 4),
            const Text(
              'Power right now',
              style: TextStyle(color: Color(0xFFB7C1BA), fontSize: 12),
            ),
            const SizedBox(height: 18),
            SizedBox(
              height: 73,
              width: double.infinity,
              child: CustomPaint(painter: _SparklinePainter(color: green)),
            ),
            const SizedBox(height: 13),
            Row(
              mainAxisAlignment: MainAxisAlignment.spaceBetween,
              children: [
                _SmallReading(
                  label: 'VOLTAGE',
                  value: '${reading.voltage.toStringAsFixed(1)} V',
                ),
                _SmallReading(
                  label: 'CURRENT',
                  value: '${reading.current.toStringAsFixed(3)} A',
                ),
                _SmallReading(
                  label: 'POWER FACTOR',
                  value: reading.powerFactor.toStringAsFixed(2),
                ),
              ],
            ),
          ],
        ),
      );

  Widget _metricCard(
    String title,
    String value,
    String unit,
    IconData icon,
    Color tint,
  ) =>
      Container(
        padding: const EdgeInsets.all(15),
        decoration: BoxDecoration(
          color: Colors.white,
          borderRadius: BorderRadius.circular(20),
        ),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Row(
              children: [
                Container(
                  width: 30,
                  height: 30,
                  decoration: BoxDecoration(
                    color: tint,
                    borderRadius: BorderRadius.circular(10),
                  ),
                  child: Icon(icon, size: 17, color: ink),
                ),
                const Spacer(),
                const Icon(Icons.arrow_outward_rounded, size: 15, color: muted),
              ],
            ),
            const SizedBox(height: 15),
            Text(
              value,
              style: const TextStyle(
                fontSize: 23,
                fontWeight: FontWeight.w800,
                color: ink,
                letterSpacing: -.6,
              ),
            ),
            const SizedBox(height: 2),
            Text(
              '$title · $unit',
              style: const TextStyle(
                fontSize: 11,
                color: muted,
                fontWeight: FontWeight.w500,
              ),
            ),
          ],
        ),
      );

  Widget _sectionHeader(String title, String action, VoidCallback onTap) => Row(
        children: [
          Expanded(
            child: Text(
              title,
              style: const TextStyle(
                fontSize: 17,
                color: ink,
                fontWeight: FontWeight.w800,
                letterSpacing: -.3,
              ),
            ),
          ),
          TextButton(
            onPressed: onTap,
            style: TextButton.styleFrom(
              foregroundColor: const Color(0xFF52705D),
              padding: const EdgeInsets.symmetric(horizontal: 4),
            ),
            child: Text(
              action,
              style: const TextStyle(fontSize: 12, fontWeight: FontWeight.w700),
            ),
          ),
        ],
      );

  Widget _applianceTile(Appliance a, int applianceIndex) => InkWell(
        onTap: () => _applianceDetails(context, a, applianceIndex),
        borderRadius: BorderRadius.circular(17),
        child: Padding(
          padding: const EdgeInsets.symmetric(vertical: 8),
          child: Row(
            children: [
              Container(
                width: 45,
                height: 45,
                decoration: BoxDecoration(
                  color: a.color,
                  borderRadius: BorderRadius.circular(15),
                ),
                child: Icon(a.icon, color: ink, size: 22),
              ),
              const SizedBox(width: 12),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      a.name,
                      style: const TextStyle(
                        fontWeight: FontWeight.w700,
                        color: ink,
                        fontSize: 13,
                      ),
                    ),
                    const SizedBox(height: 3),
                    Text(
                      'Plug ${applianceIndex + 1} · ${a.room}',
                      style: const TextStyle(fontSize: 11, color: muted),
                    ),
                  ],
                ),
              ),
              if (_hardwareMode) ...[
                IconButton(
                  tooltip: 'Rename appliance',
                  onPressed: () => _editApplianceName(context, applianceIndex),
                  icon: const Icon(Icons.edit_outlined, size: 18, color: muted),
                ),
              ],
              Column(
                crossAxisAlignment: CrossAxisAlignment.end,
                children: [
                  Text(
                    _hardwareMode && a.status != 'Live'
                        ? 'Not connected'
                        : '${a.power} W',
                    style: const TextStyle(
                      fontWeight: FontWeight.w800,
                      color: ink,
                      fontSize: 13,
                    ),
                  ),
                  const SizedBox(height: 3),
                  Text(
                    _hardwareMode && a.status != 'Live'
                        ? a.status
                        : '${a.energy.toStringAsFixed(2)} kWh today',
                    style: const TextStyle(fontSize: 10, color: muted),
                  ),
                ],
              ),
            ],
          ),
        ),
      );

  Widget _insightCard() => Container(
        padding: const EdgeInsets.all(16),
        decoration: BoxDecoration(
          color: const Color(0xFFFFF0D9),
          borderRadius: BorderRadius.circular(20),
        ),
        child: Row(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Container(
              width: 34,
              height: 34,
              decoration: BoxDecoration(
                color: const Color(0xFFFFD998),
                borderRadius: BorderRadius.circular(11),
              ),
              child: const Icon(
                Icons.lightbulb_rounded,
                color: Color(0xFF7F5B1F),
                size: 19,
              ),
            ),
            const SizedBox(width: 11),
            const Expanded(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Text(
                    'A small energy win',
                    style: TextStyle(
                      color: ink,
                      fontWeight: FontWeight.w800,
                      fontSize: 13,
                    ),
                  ),
                  SizedBox(height: 5),
                  Text(
                    'Your desk lamp is drawing a little power in standby. Unplugging it could save about ₹2 this month.',
                    style: TextStyle(
                      color: Color(0xFF6F634D),
                      fontSize: 11,
                      height: 1.45,
                    ),
                  ),
                ],
              ),
            ),
          ],
        ),
      );

  Widget _appliancesPage() => CustomScrollView(
        slivers: [
          SliverPadding(
            padding: const EdgeInsets.fromLTRB(22, 22, 22, 26),
            sliver: SliverList.list(
              children: [
                _pageHeading(
                  'Your appliances',
                  'Compare energy use across each connected load.',
                ),
                const SizedBox(height: 18),
                _demoBanner(),
                if (_hardwareMode) ...[
                  const SizedBox(height: 12),
                  Align(
                    alignment: Alignment.centerRight,
                    child: FilledButton.tonalIcon(
                      onPressed: () => _editApplianceName(
                        context,
                        _hardwareApplianceNames.length,
                      ),
                      icon: const Icon(Icons.add_rounded),
                      label: const Text('Add appliance'),
                    ),
                  ),
                ],
                const SizedBox(height: 18),
                _appliancePeriodSummary(),
                const SizedBox(height: 22),
                Row(
                  children: [
                    const Expanded(
                      child: Text(
                        'Consumption ranking',
                        style: TextStyle(
                          color: ink,
                          fontSize: 16,
                          fontWeight: FontWeight.w800,
                        ),
                      ),
                    ),
                    _periodSwitch(),
                  ],
                ),
                const SizedBox(height: 14),
                ..._visibleAppliances.asMap().entries.map(
                      (entry) => _rankingCard(entry.value, entry.key),
                    ),
                if (weekly) ...[
                  const SizedBox(height: 7),
                  _weeklyChargesBreakdown(),
                ],
                const SizedBox(height: 14),
                Text(
                  _hardwareMode
                      ? 'Live readings appear for connected switches. New entries wait for a switch.'
                      : 'Rankings use sample readings and an example tariff of ₹8 per kWh.',
                  style: TextStyle(color: muted, fontSize: 11, height: 1.4),
                ),
              ],
            ),
          ),
        ],
      );

  Widget _appliancePeriodSummary() {
    final dayEnergy = _visibleAppliances.fold<double>(
      0,
      (sum, appliance) => sum + appliance.energy,
    );
    final periodEnergy = dayEnergy * (weekly ? 7 : 1);
    final periodLabel = weekly ? 'This week' : 'Today';
    return Container(
      padding: const EdgeInsets.all(17),
      decoration: BoxDecoration(
        color: ink,
        borderRadius: BorderRadius.circular(22),
      ),
      child: Row(
        children: [
          const Icon(Icons.bolt_rounded, color: green),
          const SizedBox(width: 12),
          Expanded(
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Text(
                  '$periodLabel · ${periodEnergy.toStringAsFixed(2)} kWh',
                  style: const TextStyle(
                    color: Colors.white,
                    fontWeight: FontWeight.w700,
                    fontSize: 13,
                  ),
                ),
                const SizedBox(height: 4),
                Text(
                  'Estimated charge: ₹${(periodEnergy * tariffPerKwh).toStringAsFixed(2)}',
                  style: const TextStyle(
                    color: green,
                    fontWeight: FontWeight.w800,
                    fontSize: 14,
                  ),
                ),
              ],
            ),
          ),
        ],
      ),
    );
  }

  Widget _weeklyChargesBreakdown() {
    final dayEnergy = _visibleAppliances.fold<double>(
      0,
      (sum, appliance) => sum + appliance.energy,
    );
    final today = DateTime.now();
    return Container(
      padding: const EdgeInsets.all(16),
      decoration: BoxDecoration(
        color: Colors.white,
        borderRadius: BorderRadius.circular(19),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          const Text(
            'Estimated charges by day',
            style: TextStyle(
              color: ink,
              fontSize: 14,
              fontWeight: FontWeight.w800,
            ),
          ),
          const SizedBox(height: 4),
          const Text(
            'Example tariff: ₹8 per kWh',
            style: TextStyle(color: muted, fontSize: 10),
          ),
          const SizedBox(height: 10),
          ...List<Widget>.generate(7, (index) {
            final date = DateTime(
              today.year,
              today.month,
              today.day,
            ).subtract(Duration(days: 6 - index));
            final energy = dayEnergy * _weeklyDayFactors[index];
            final dateLabel =
                '${date.day.toString().padLeft(2, '0')}/${date.month.toString().padLeft(2, '0')}';
            return Padding(
              padding: const EdgeInsets.symmetric(vertical: 7),
              child: Row(
                children: [
                  SizedBox(
                    width: 74,
                    child: Text(
                      '${const [
                        'Mon',
                        'Tue',
                        'Wed',
                        'Thu',
                        'Fri',
                        'Sat',
                        'Sun'
                      ][date.weekday - 1]} · $dateLabel',
                      style: const TextStyle(
                        color: ink,
                        fontSize: 11,
                        fontWeight: FontWeight.w700,
                      ),
                    ),
                  ),
                  Expanded(
                    child: Text(
                      '${energy.toStringAsFixed(2)} kWh',
                      style: const TextStyle(color: muted, fontSize: 11),
                    ),
                  ),
                  Text(
                    '₹${(energy * tariffPerKwh).toStringAsFixed(2)}',
                    style: const TextStyle(
                      color: ink,
                      fontSize: 12,
                      fontWeight: FontWeight.w800,
                    ),
                  ),
                ],
              ),
            );
          }),
        ],
      ),
    );
  }

  Widget _periodSwitch() => Container(
        padding: const EdgeInsets.all(3),
        decoration: BoxDecoration(
          color: const Color(0xFFE8EAE2),
          borderRadius: BorderRadius.circular(12),
        ),
        child: Row(
          children: [_periodButton('Day', false), _periodButton('Week', true)],
        ),
      );

  Widget _periodButton(String label, bool value) => GestureDetector(
        onTap: () => setState(() => weekly = value),
        child: AnimatedContainer(
          duration: const Duration(milliseconds: 160),
          padding: const EdgeInsets.symmetric(horizontal: 10, vertical: 6),
          decoration: BoxDecoration(
            color: weekly == value ? Colors.white : Colors.transparent,
            borderRadius: BorderRadius.circular(9),
          ),
          child: Text(
            label,
            style: TextStyle(
              fontSize: 11,
              fontWeight: FontWeight.w700,
              color: weekly == value ? ink : muted,
            ),
          ),
        ),
      );

  Widget _rankingCard(Appliance a, int applianceIndex) {
    final totalEnergy = _visibleAppliances.fold<double>(
      0,
      (sum, item) => sum + item.energy,
    );
    final fraction = totalEnergy == 0 ? 0.0 : a.energy / totalEnergy;
    final energy = a.energy * (weekly ? 7 : 1);
    return InkWell(
      onTap: () => _applianceDetails(context, a, applianceIndex),
      borderRadius: BorderRadius.circular(18),
      child: Container(
        margin: const EdgeInsets.only(bottom: 11),
        padding: const EdgeInsets.all(15),
        decoration: BoxDecoration(
          color: Colors.white,
          borderRadius: BorderRadius.circular(18),
        ),
        child: Column(
          children: [
            Row(
              children: [
                Container(
                  width: 39,
                  height: 39,
                  decoration: BoxDecoration(
                    color: a.color,
                    borderRadius: BorderRadius.circular(13),
                  ),
                  child: Icon(a.icon, color: ink, size: 20),
                ),
                const SizedBox(width: 11),
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Text(
                        a.name,
                        style: const TextStyle(
                          color: ink,
                          fontWeight: FontWeight.w700,
                          fontSize: 13,
                        ),
                      ),
                      Text(
                        'Plug ${applianceIndex + 1} · ${a.room}',
                        style: const TextStyle(color: muted, fontSize: 10),
                      ),
                    ],
                  ),
                ),
                Text(
                  '${energy.toStringAsFixed(2)} kWh',
                  style: const TextStyle(
                    color: ink,
                    fontSize: 12,
                    fontWeight: FontWeight.w800,
                  ),
                ),
              ],
            ),
            const SizedBox(height: 8),
            Align(
              alignment: Alignment.centerLeft,
              child: Text(
                _hardwareMode
                    ? (a.status == 'Live'
                        ? 'LIVE SWITCH DATA · TAP GRAPH FOR DETAILS'
                        : 'WAITING FOR SWITCH DATA')
                    : 'SIMULATED ESTIMATE · TAP GRAPH FOR DETAILS',
                style: TextStyle(
                  color: muted,
                  fontSize: 8,
                  fontWeight: FontWeight.w700,
                  letterSpacing: .4,
                ),
              ),
            ),
            const SizedBox(height: 6),
            SizedBox(
              height: 58,
              width: double.infinity,
              child: CustomPaint(
                painter: _ApplianceSparklinePainter(
                  _appliancePoints(
                    a,
                    limit: 32,
                  ).map((point) => point.watts).toList(),
                  a.color,
                ),
                child: const SizedBox.expand(),
              ),
            ),
            const SizedBox(height: 8),
            ClipRRect(
              borderRadius: BorderRadius.circular(10),
              child: LinearProgressIndicator(
                value: fraction,
                minHeight: 7,
                backgroundColor: const Color(0xFFF0F1EC),
                color: const Color(0xFF89B96B),
              ),
            ),
            const SizedBox(height: 9),
            Row(
              children: [
                Text(
                  '${(fraction * 100).round()}% of tracked use',
                  style: const TextStyle(color: muted, fontSize: 10),
                ),
                const Spacer(),
                Text(
                  '₹${(energy * tariffPerKwh).toStringAsFixed(2)} · ${weekly ? 'week' : 'today'}',
                  style: const TextStyle(
                    color: ink,
                    fontWeight: FontWeight.w700,
                    fontSize: 11,
                  ),
                ),
              ],
            ),
          ],
        ),
      ),
    );
  }

  Widget _historyPage() {
    final readings = _applianceTrendReadings;
    final events = <MapEntry<DemoReading, String>>[];
    for (var i = 1; i < readings.length; i++) {
      final before = readings[i - 1];
      final current = readings[i];
      final powerChange = (current.power - before.power).abs() /
          math.max(before.power.abs(), 1);
      final voltageChange = (current.voltage - before.voltage).abs() /
          math.max(before.voltage.abs(), 1);
      final currentChange = (current.current - before.current).abs() /
          math.max(before.current.abs(), .05);
      final largestChange = <String, double>{
        'Power': powerChange,
        'Voltage': voltageChange,
        'Current': currentChange,
      }.entries.reduce((a, b) => a.value >= b.value ? a : b);
      final threshold = switch (largestChange.key) {
        'Voltage' => .04,
        'Current' => .4,
        _ => .35,
      };
      if (largestChange.value >= threshold) {
        events.add(MapEntry(current, largestChange.key));
      }
    }
    final majorEvents =
        events.length > 8 ? events.sublist(events.length - 8) : events;
    final sourceLabel = _chartSourceLabel;

    return CustomScrollView(
      slivers: [
        SliverPadding(
          padding: const EdgeInsets.fromLTRB(22, 22, 22, 26),
          sliver: SliverList.list(
            children: [
              _pageHeading(
                'Fluctuation alerts',
                'Only notable changes in voltage, current, and power are shown.',
              ),
              const SizedBox(height: 18),
              _demoBanner(),
              const SizedBox(height: 14),
              Row(
                children: [
                  Expanded(
                    child: _metricCard(
                      'Major events',
                      '${majorEvents.length}',
                      'detected',
                      Icons.notifications_active_outlined,
                      const Color(0xFFFFE7E0),
                    ),
                  ),
                  const SizedBox(width: 10),
                  Expanded(
                    child: _metricCard(
                      'Latest power',
                      (readings.isEmpty ? 0.0 : readings.last.power)
                          .toStringAsFixed(0),
                      'W',
                      Icons.bolt_rounded,
                      const Color(0xFFE7F2DD),
                    ),
                  ),
                ],
              ),
              const SizedBox(height: 14),
              Container(
                padding: const EdgeInsets.all(16),
                decoration: BoxDecoration(
                  color: Colors.white,
                  borderRadius: BorderRadius.circular(20),
                ),
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      'Power fluctuations · $sourceLabel',
                      style: const TextStyle(
                        color: ink,
                        fontSize: 14,
                        fontWeight: FontWeight.w800,
                      ),
                    ),
                    const SizedBox(height: 14),
                    SizedBox(
                      height: 145,
                      child: CustomPaint(
                        painter: _HistoryChartPainter(readings),
                        child: const SizedBox.expand(),
                      ),
                    ),
                    const SizedBox(height: 7),
                    const Row(
                      mainAxisAlignment: MainAxisAlignment.spaceBetween,
                      children: [
                        Text(
                          'START',
                          style: TextStyle(color: muted, fontSize: 9),
                        ),
                        Text(
                          'READING WINDOW',
                          style: TextStyle(color: muted, fontSize: 9),
                        ),
                        Text(
                          'LATEST',
                          style: TextStyle(color: muted, fontSize: 9),
                        ),
                      ],
                    ),
                  ],
                ),
              ),
              const SizedBox(height: 19),
              const Text(
                'Major fluctuations',
                style: TextStyle(
                  color: ink,
                  fontSize: 15,
                  fontWeight: FontWeight.w800,
                ),
              ),
              const SizedBox(height: 9),
              if (majorEvents.isEmpty)
                Container(
                  padding: const EdgeInsets.all(16),
                  decoration: BoxDecoration(
                    color: Colors.white,
                    borderRadius: BorderRadius.circular(18),
                  ),
                  child: const Row(
                    children: [
                      Icon(
                        Icons.check_circle_outline_rounded,
                        color: Color(0xFF5D8B4F),
                      ),
                      SizedBox(width: 10),
                      Expanded(
                        child: Text(
                          'No major fluctuations detected in this reading window.',
                          style: TextStyle(
                            color: muted,
                            fontSize: 12,
                            height: 1.4,
                          ),
                        ),
                      ),
                    ],
                  ),
                )
              else
                ...majorEvents.reversed.map(
                  (event) => _alertEventCard(event.key, event.value),
                ),
              const SizedBox(height: 8),
              Text(
                _backendHistory.isEmpty
                    ? (widget.autoConnect
                        ? 'Waiting for Wokwi readings. Start the simulator to populate this chart and detect fluctuations.'
                        : 'Demo preview readings are shown here. Connect the backend to see fluctuations from the Wokwi simulation.')
                    : 'Alerts use changes between consecutive $sourceLabel readings. Appliance splits remain estimates until each plug reports separately.',
                style: const TextStyle(
                  color: muted,
                  fontSize: 10,
                  height: 1.45,
                ),
              ),
            ],
          ),
        ),
      ],
    );
  }

  Widget _alertEventCard(DemoReading reading, String metric) => Container(
        margin: const EdgeInsets.only(bottom: 8),
        padding: const EdgeInsets.all(13),
        decoration: BoxDecoration(
          color: Colors.white,
          borderRadius: BorderRadius.circular(17),
        ),
        child: Row(
          children: [
            Container(
              width: 37,
              height: 37,
              decoration: BoxDecoration(
                color: const Color(0xFFFFE7E0),
                borderRadius: BorderRadius.circular(12),
              ),
              child: const Icon(
                Icons.bolt_rounded,
                color: Color(0xFFB75B46),
                size: 19,
              ),
            ),
            const SizedBox(width: 11),
            Expanded(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Text(
                    '$metric fluctuation',
                    style: TextStyle(
                      color: ink,
                      fontSize: 12,
                      fontWeight: FontWeight.w800,
                    ),
                  ),
                  Text(
                    '${reading.voltage.toStringAsFixed(1)} V · ${reading.current.toStringAsFixed(2)} A',
                    style: const TextStyle(color: muted, fontSize: 10),
                  ),
                ],
              ),
            ),
            Text(
              '${reading.power.toStringAsFixed(0)} W',
              style: const TextStyle(
                color: ink,
                fontSize: 12,
                fontWeight: FontWeight.w800,
              ),
            ),
          ],
        ),
      );

  Widget _historyTableRow({
    required String time,
    required String voltage,
    required String current,
    required String power,
    required String energy,
    bool header = false,
  }) =>
      Container(
        padding: const EdgeInsets.symmetric(horizontal: 9, vertical: 10),
        decoration: BoxDecoration(
          color: header ? const Color(0xFFE8EAE2) : Colors.white,
          border: Border(bottom: BorderSide(color: const Color(0xFFEDEFEB))),
        ),
        child: Row(
          children: [
            SizedBox(
              width: 54,
              child: Text(
                time,
                style: TextStyle(
                  color: header ? ink : muted,
                  fontSize: 9,
                  fontWeight: header ? FontWeight.w800 : FontWeight.w500,
                ),
              ),
            ),
            Expanded(
              child: Text(
                voltage,
                textAlign: TextAlign.right,
                style: TextStyle(
                  color: ink,
                  fontSize: 9,
                  fontWeight: header ? FontWeight.w800 : FontWeight.w500,
                ),
              ),
            ),
            Expanded(
              child: Text(
                current,
                textAlign: TextAlign.right,
                style: TextStyle(
                  color: ink,
                  fontSize: 9,
                  fontWeight: header ? FontWeight.w800 : FontWeight.w500,
                ),
              ),
            ),
            Expanded(
              child: Text(
                power,
                textAlign: TextAlign.right,
                style: TextStyle(
                  color: ink,
                  fontSize: 9,
                  fontWeight: header ? FontWeight.w800 : FontWeight.w500,
                ),
              ),
            ),
            Expanded(
              child: Text(
                energy,
                textAlign: TextAlign.right,
                style: TextStyle(
                  color: ink,
                  fontSize: 9,
                  fontWeight: header ? FontWeight.w800 : FontWeight.w500,
                ),
              ),
            ),
          ],
        ),
      );

  Widget _interactiveInsightsChart() {
    final samples = _chartSamples();
    final selectedIndex = selectedChartIndex.clamp(0, samples.length - 1);
    final selected = samples[selectedIndex];
    final unit = switch (chartMetric) {
      'Cost' => '₹',
      'Power' => 'W',
      _ => 'kWh',
    };
    return Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        Wrap(
          spacing: 7,
          children: ['Energy', 'Cost', 'Power'].map((metric) {
            final active = chartMetric == metric;
            return ChoiceChip(
              label: Text(metric),
              selected: active,
              onSelected: (_) => setState(() => chartMetric = metric),
              selectedColor: const Color(0xFFE6F0DE),
              labelStyle: TextStyle(
                color: active ? ink : muted,
                fontWeight: FontWeight.w700,
                fontSize: 11,
              ),
              visualDensity: VisualDensity.compact,
              side: BorderSide.none,
              showCheckmark: false,
            );
          }).toList(),
        ),
        const SizedBox(height: 11),
        Row(
          children: [
            Text(
              chartMetric == 'Energy'
                  ? (weekly ? 'Energy used each day' : 'Energy used each hour')
                  : chartMetric == 'Cost'
                      ? (weekly
                          ? 'Estimated cost each day'
                          : 'Estimated cost each hour')
                      : (weekly
                          ? 'Average power each day'
                          : 'Average power each hour'),
              style: const TextStyle(color: muted, fontSize: 10),
            ),
            const Spacer(),
            Text(
              weekly ? '7 days' : '24 hours',
              style: const TextStyle(color: muted, fontSize: 10),
            ),
          ],
        ),
        const SizedBox(height: 9),
        SizedBox(
          height: 180,
          child: LayoutBuilder(
            builder: (context, constraints) => GestureDetector(
              behavior: HitTestBehavior.opaque,
              onTapDown: (details) => _selectChartPoint(
                details.localPosition.dx,
                constraints.maxWidth,
                samples.length,
              ),
              onHorizontalDragUpdate: (details) => _selectChartPoint(
                details.localPosition.dx,
                constraints.maxWidth,
                samples.length,
              ),
              child: CustomPaint(
                size: Size.infinite,
                painter: _ChartPainter(
                  values: samples.map(_chartValue).toList(),
                  selectedIndex: selectedIndex,
                  weekly: weekly,
                  unit: unit,
                ),
              ),
            ),
          ),
        ),
        Row(
          mainAxisAlignment: MainAxisAlignment.spaceBetween,
          children: [
            Text(
              samples.first.label,
              style: const TextStyle(color: muted, fontSize: 9),
            ),
            Text(
              samples[samples.length ~/ 2].label,
              style: const TextStyle(color: muted, fontSize: 9),
            ),
            Text(
              samples.last.label,
              style: const TextStyle(color: muted, fontSize: 9),
            ),
          ],
        ),
        const SizedBox(height: 14),
        Container(
          width: double.infinity,
          padding: const EdgeInsets.all(14),
          decoration: BoxDecoration(
            color: const Color(0xFFF4F6F0),
            borderRadius: BorderRadius.circular(16),
          ),
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Text(
                weekly
                    ? '${selected.label} · selected day'
                    : '${selected.label} · selected hour',
                style: const TextStyle(
                  color: ink,
                  fontSize: 12,
                  fontWeight: FontWeight.w800,
                ),
              ),
              const SizedBox(height: 10),
              Wrap(
                runSpacing: 10,
                children: [
                  _chartDetail(
                    'Energy',
                    '${selected.energy.toStringAsFixed(3)} kWh',
                  ),
                  _chartDetail(
                    'Estimated cost',
                    '₹${selected.cost.toStringAsFixed(2)}',
                  ),
                  _chartDetail(
                    'Average power',
                    '${selected.power.toStringAsFixed(1)} W',
                  ),
                  _chartDetail(
                    'Voltage',
                    '${selected.voltage.toStringAsFixed(1)} V',
                  ),
                  _chartDetail(
                    'Current',
                    '${selected.current.toStringAsFixed(3)} A',
                  ),
                ],
              ),
              const SizedBox(height: 8),
              const Text(
                'Cost uses the example tariff of ₹8/kWh. Tap or drag across the graph to inspect another point.',
                style: TextStyle(color: muted, fontSize: 9, height: 1.4),
              ),
            ],
          ),
        ),
      ],
    );
  }

  Widget _chartDetail(String label, String value) => SizedBox(
        width: 130,
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Text(label, style: const TextStyle(color: muted, fontSize: 9)),
            const SizedBox(height: 2),
            Text(
              value,
              style: const TextStyle(
                color: ink,
                fontSize: 12,
                fontWeight: FontWeight.w800,
              ),
            ),
          ],
        ),
      );

  void _selectChartPoint(double x, double width, int count) {
    if (width <= 0) return;
    final index = ((x / width) * count).floor().clamp(0, count - 1);
    if (index != selectedChartIndex) setState(() => selectedChartIndex = index);
  }

  Widget _insightsPage() => CustomScrollView(
        slivers: [
          SliverPadding(
            padding: const EdgeInsets.fromLTRB(22, 22, 22, 28),
            sliver: SliverList.list(
              children: [
                _pageHeading(
                  'Energy insights',
                  'Understand what is using energy and what you could change.',
                ),
                const SizedBox(height: 18),
                _demoBanner(),
                const SizedBox(height: 18),
                Container(
                  padding: const EdgeInsets.all(18),
                  decoration: BoxDecoration(
                    color: Colors.white,
                    borderRadius: BorderRadius.circular(22),
                  ),
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Row(
                        children: [
                          const Expanded(
                            child: Text(
                              'Energy over time',
                              style: TextStyle(
                                color: ink,
                                fontSize: 15,
                                fontWeight: FontWeight.w800,
                              ),
                            ),
                          ),
                          _periodSwitch(),
                        ],
                      ),
                      const SizedBox(height: 13),
                      _interactiveInsightsChart(),
                    ],
                  ),
                ),
                const SizedBox(height: 14),
                _hardwareMode
                    ? _infoCard(
                        Icons.add_link_rounded,
                        const Color(0xFFE7F2DD),
                        'Add a switch',
                        'Use Add appliance to name another switch when you connect it.',
                      )
                    : _insightCard(),
                const SizedBox(height: 13),
                _infoCard(
                  Icons.warning_amber_rounded,
                  const Color(0xFFFFE7E0),
                  'Unusual usage',
                  _hardwareMode
                      ? 'Usage insights will appear after the connected switch has collected enough readings.'
                      : 'No abnormal consumption patterns detected in this sample period.',
                ),
                const SizedBox(height: 11),
                _infoCard(
                  Icons.eco_outlined,
                  const Color(0xFFE3F0DE),
                  'Standby check',
                  _hardwareMode
                      ? 'Only connected switches appear here. Add a switch when you connect another appliance.'
                      : 'The desk lamp uses a small amount of standby power in this demo.',
                ),
                const SizedBox(height: 17),
                const Text(
                  'Insights are illustrative only. Real detection requires logged hardware readings over time.',
                  style: TextStyle(color: muted, fontSize: 11, height: 1.45),
                ),
              ],
            ),
          ),
        ],
      );

  Widget _pageHeading(String title, String subtitle) => Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Text(
            title,
            style: const TextStyle(
              fontSize: 27,
              height: 1.1,
              letterSpacing: -.8,
              color: ink,
              fontWeight: FontWeight.w800,
            ),
          ),
          const SizedBox(height: 7),
          Text(
            subtitle,
            style: const TextStyle(color: muted, fontSize: 12, height: 1.45),
          ),
        ],
      );

  Widget _infoCard(IconData icon, Color color, String title, String text) =>
      Container(
        padding: const EdgeInsets.all(15),
        decoration: BoxDecoration(
          color: Colors.white,
          borderRadius: BorderRadius.circular(18),
        ),
        child: Row(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Container(
              width: 35,
              height: 35,
              decoration: BoxDecoration(
                color: color,
                borderRadius: BorderRadius.circular(12),
              ),
              child: Icon(icon, color: ink, size: 19),
            ),
            const SizedBox(width: 11),
            Expanded(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Text(
                    title,
                    style: const TextStyle(
                      color: ink,
                      fontWeight: FontWeight.w800,
                      fontSize: 13,
                    ),
                  ),
                  const SizedBox(height: 4),
                  Text(
                    text,
                    style: const TextStyle(
                      color: muted,
                      fontSize: 11,
                      height: 1.4,
                    ),
                  ),
                ],
              ),
            ),
          ],
        ),
      );

  void _applianceDetails(
    BuildContext context,
    Appliance appliance,
    int applianceIndex,
  ) {
    Navigator.of(context).push<void>(
      MaterialPageRoute(
        builder: (_) => _ApplianceDetailPage(
          appliance: appliance,
          plugNumber: applianceIndex + 1,
          share: _applianceShare(appliance),
          readingsProvider: () => _applianceTrendReadings,
          liveReadingProvider: () => liveReading,
          sourceLabelProvider: () => _chartSourceLabel,
          connectedProvider: () => _connected,
          tariffPerKwh: tariffPerKwh,
        ),
      ),
    );
  }

  void _showInfo(BuildContext context) => showAboutDialog(
        context: context,
        applicationName: 'VoltIQ',
        applicationVersion: 'Prototype · Demo mode',
        applicationLegalese:
            'Electrical metrics are live when connected; historical charts and appliance breakdowns are illustrative samples.',
      );
}

class _SmallReading extends StatelessWidget {
  const _SmallReading({required this.label, required this.value});
  final String label;
  final String value;
  @override
  Widget build(BuildContext context) => Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Text(
            label,
            style: const TextStyle(
              color: Color(0xFF9BA79E),
              fontSize: 8,
              letterSpacing: .7,
              fontWeight: FontWeight.w700,
            ),
          ),
          const SizedBox(height: 4),
          Text(
            value,
            style: const TextStyle(
              color: Colors.white,
              fontSize: 11,
              fontWeight: FontWeight.w700,
            ),
          ),
        ],
      );
}

class _SparklinePainter extends CustomPainter {
  _SparklinePainter({required this.color});
  final Color color;
  @override
  void paint(Canvas canvas, Size size) {
    final points = <double>[
      .62,
      .55,
      .59,
      .45,
      .48,
      .51,
      .34,
      .39,
      .47,
      .41,
      .32,
      .38,
      .28,
      .35,
      .3,
      .42,
      .33,
      .27,
      .31,
      .22,
      .28,
      .18,
      .23,
      .2,
      .3,
      .24,
      .16,
      .21,
      .18,
      .25,
      .2,
    ];
    final line = Paint()
      ..color = color
      ..strokeWidth = 2.2
      ..style = PaintingStyle.stroke
      ..strokeCap = StrokeCap.round
      ..strokeJoin = StrokeJoin.round;
    final fill = Paint()
      ..shader = LinearGradient(
        colors: [color.withValues(alpha: .25), color.withValues(alpha: 0)],
      ).createShader(Offset.zero & size);
    final path = Path();
    for (var i = 0; i < points.length; i++) {
      final p = Offset(
        size.width * i / (points.length - 1),
        points[i] * size.height,
      );
      if (i == 0) {
        path.moveTo(p.dx, p.dy);
      } else {
        path.lineTo(p.dx, p.dy);
      }
    }
    final area = Path.from(path)
      ..lineTo(size.width, size.height)
      ..lineTo(0, size.height)
      ..close();
    canvas.drawPath(area, fill);
    canvas.drawPath(path, line);
  }

  @override
  bool shouldRepaint(covariant _SparklinePainter oldDelegate) =>
      oldDelegate.color != color;
}

class _ChartPainter extends CustomPainter {
  _ChartPainter({
    required this.values,
    required this.selectedIndex,
    required this.weekly,
    required this.unit,
  });
  final List<double> values;
  final int selectedIndex;
  final bool weekly;
  final String unit;

  @override
  void paint(Canvas canvas, Size size) {
    if (values.isEmpty || size.isEmpty) return;
    const left = 42.0;
    const right = 8.0;
    const top = 14.0;
    const bottom = 22.0;
    final plotWidth = size.width - left - right;
    final plotHeight = size.height - top - bottom;
    final maxValue = values.reduce((a, b) => a > b ? a : b);
    final scaleMax = maxValue <= 0 ? 1.0 : maxValue * 1.18;
    final grid = Paint()
      ..color = const Color(0xFFEDEFEB)
      ..strokeWidth = 1;
    for (var i = 0; i < 4; i++) {
      final fraction = i / 3;
      final y = top + plotHeight * fraction;
      canvas.drawLine(Offset(left, y), Offset(size.width - right, y), grid);
      final label = TextPainter(
        text: TextSpan(
          text: (scaleMax * (1 - fraction)).toStringAsFixed(1),
          style: const TextStyle(color: muted, fontSize: 8),
        ),
        textDirection: TextDirection.ltr,
      )..layout(maxWidth: left - 4);
      label.paint(canvas, Offset(left - label.width - 5, y - label.height / 2));
    }
    final path = Path();
    for (var i = 0; i < values.length; i++) {
      final x =
          left + plotWidth * (values.length == 1 ? 0 : i / (values.length - 1));
      final y = top + plotHeight * (1 - values[i] / scaleMax);
      if (i == 0) {
        path.moveTo(x, y);
      } else {
        path.lineTo(x, y);
      }
    }
    final fill = Path.from(path)
      ..lineTo(size.width - right, size.height - bottom)
      ..lineTo(left, size.height - bottom)
      ..close();
    canvas.drawPath(
      fill,
      Paint()
        ..shader = const LinearGradient(
          begin: Alignment.topCenter,
          end: Alignment.bottomCenter,
          colors: [Color(0x668DBE73), Color(0x008DBE73)],
        ).createShader(Offset.zero & size),
    );
    canvas.drawPath(
      path,
      Paint()
        ..color = const Color(0xFF6D9E56)
        ..strokeWidth = 2.5
        ..style = PaintingStyle.stroke
        ..strokeCap = StrokeCap.round
        ..strokeJoin = StrokeJoin.round,
    );
    for (var i = 0; i < values.length; i++) {
      final point = Offset(
        left + plotWidth * (values.length == 1 ? 0 : i / (values.length - 1)),
        top + plotHeight * (1 - values[i] / scaleMax),
      );
      canvas.drawCircle(
        point,
        i == selectedIndex ? 5 : 2.3,
        Paint()..color = i == selectedIndex ? ink : const Color(0xFF6D9E56),
      );
      if (i == selectedIndex) {
        canvas.drawLine(
          Offset(point.dx, top),
          Offset(point.dx, size.height - bottom),
          Paint()
            ..color = ink.withValues(alpha: .25)
            ..strokeWidth = 1,
        );
        canvas.drawCircle(
          point,
          8,
          Paint()..color = ink.withValues(alpha: .12),
        );
      }
    }
  }

  @override
  bool shouldRepaint(covariant _ChartPainter oldDelegate) =>
      oldDelegate.weekly != weekly ||
      oldDelegate.selectedIndex != selectedIndex ||
      oldDelegate.unit != unit ||
      oldDelegate.values != values;
}

class _ApplianceSparklinePainter extends CustomPainter {
  const _ApplianceSparklinePainter(this.values, this.color);
  final List<double> values;
  final Color color;
  @override
  void paint(Canvas canvas, Size size) {
    if (values.isEmpty || size.isEmpty) return;
    final peak = values.fold<double>(1, (a, b) => math.max(a, b));
    final line = Path();
    for (var i = 0; i < values.length; i++) {
      final x = size.width * i / math.max(values.length - 1, 1);
      final y = size.height * (.86 - values[i] / peak * .68);
      if (i == 0) {
        line.moveTo(x, y);
      } else {
        line.lineTo(x, y);
      }
    }
    final area = Path.from(line)
      ..lineTo(size.width, size.height)
      ..lineTo(0, size.height)
      ..close();
    canvas.drawPath(area, Paint()..color = color.withValues(alpha: .24));
    canvas.drawPath(
      line,
      Paint()
        ..color = const Color(0xFF5E8761)
        ..strokeWidth = 2
        ..style = PaintingStyle.stroke
        ..strokeCap = StrokeCap.round
        ..strokeJoin = StrokeJoin.round,
    );
  }

  @override
  bool shouldRepaint(covariant _ApplianceSparklinePainter oldDelegate) =>
      !identical(values, oldDelegate.values) || color != oldDelegate.color;
}

class _ApplianceDetailPage extends StatefulWidget {
  const _ApplianceDetailPage({
    required this.appliance,
    required this.plugNumber,
    required this.share,
    required this.readingsProvider,
    required this.liveReadingProvider,
    required this.sourceLabelProvider,
    required this.connectedProvider,
    required this.tariffPerKwh,
  });
  final Appliance appliance;
  final int plugNumber;
  final double share;
  final List<DemoReading> Function() readingsProvider;
  final DemoReading Function() liveReadingProvider;
  final String Function() sourceLabelProvider;
  final bool Function() connectedProvider;
  final double tariffPerKwh;
  @override
  State<_ApplianceDetailPage> createState() => _ApplianceDetailPageState();
}

class _ApplianceDetailPageState extends State<_ApplianceDetailPage> {
  bool showSession = false;
  int selectedIndex = 0;
  late final Timer refreshTimer;
  @override
  void initState() {
    super.initState();
    refreshTimer = Timer.periodic(const Duration(seconds: 1), (_) {
      if (mounted && widget.connectedProvider()) setState(() {});
    });
  }

  @override
  void dispose() {
    refreshTimer.cancel();
    super.dispose();
  }

  List<ApplianceChartPoint> get points {
    final readings = widget.readingsProvider();
    final start =
        showSession || readings.length <= 120 ? 0 : readings.length - 120;
    return readings
        .skip(start)
        .map(
          (reading) => ApplianceChartPoint(
            time: reading.time,
            watts: reading.power * widget.share,
          ),
        )
        .toList(growable: false);
  }

  void selectPoint(double x, double width) {
    if (width <= 0 || points.length < 2) return;
    final index = ((x / width) * points.length).round().clamp(
          0,
          points.length - 1,
        );
    if (index != selectedIndex) setState(() => selectedIndex = index);
  }

  String timeLabel(DateTime value) =>
      '${value.hour.toString().padLeft(2, '0')}:${value.minute.toString().padLeft(2, '0')}:${value.second.toString().padLeft(2, '0')}';
  @override
  Widget build(BuildContext context) {
    final chartPoints = points;
    if (chartPoints.isEmpty) {
      return Scaffold(
        backgroundColor: paper,
        appBar: AppBar(
          backgroundColor: paper,
          title: Text(
            widget.appliance.name,
            style: const TextStyle(color: ink, fontWeight: FontWeight.w800),
          ),
        ),
        body: const Center(
          child: Padding(
            padding: EdgeInsets.all(28),
            child: Text(
              'Waiting for Wokwi readings. Start the simulator and this graph will fill with the measured stream.',
              textAlign: TextAlign.center,
              style: TextStyle(color: muted, height: 1.5),
            ),
          ),
        ),
      );
    }
    final safeIndex = selectedIndex.clamp(0, chartPoints.length - 1);
    final selected = chartPoints[safeIndex];
    final latest = widget.liveReadingProvider();
    final latestPower = latest.power * widget.share;
    final averagePower =
        chartPoints.fold<double>(0, (sum, point) => sum + point.watts) /
            chartPoints.length;
    final peakPower = chartPoints.fold<double>(
      0,
      (peak, point) => math.max(peak, point.watts),
    );
    final energy = widget.connectedProvider()
        ? latest.energy * widget.share
        : widget.appliance.energy;
    final sourceLabel = widget.sourceLabelProvider();
    return Scaffold(
      backgroundColor: paper,
      appBar: AppBar(
        backgroundColor: paper,
        title: Text(
          widget.appliance.name,
          style: const TextStyle(color: ink, fontWeight: FontWeight.w800),
        ),
      ),
      body: SafeArea(
        top: false,
        child: ListView(
          padding: const EdgeInsets.fromLTRB(22, 10, 22, 28),
          children: [
            Row(
              children: [
                Container(
                  width: 48,
                  height: 48,
                  decoration: BoxDecoration(
                    color: widget.appliance.color,
                    borderRadius: BorderRadius.circular(15),
                  ),
                  child: Icon(widget.appliance.icon, color: ink, size: 24),
                ),
                const SizedBox(width: 12),
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Text(
                        'Plug ${widget.plugNumber} · ${widget.appliance.room}',
                        style: const TextStyle(
                          color: ink,
                          fontWeight: FontWeight.w700,
                        ),
                      ),
                      Text(
                        widget.connectedProvider()
                            ? sourceLabel
                            : 'Demo preview · simulated readings',
                        style: const TextStyle(color: muted, fontSize: 11),
                      ),
                    ],
                  ),
                ),
                Icon(
                  widget.connectedProvider()
                      ? Icons.sensors_rounded
                      : Icons.science_outlined,
                  color: widget.connectedProvider()
                      ? const Color(0xFF638F4E)
                      : muted,
                ),
              ],
            ),
            const SizedBox(height: 12),
            Container(
              padding: const EdgeInsets.all(12),
              decoration: BoxDecoration(
                color: const Color(0xFFE7F2DD),
                borderRadius: BorderRadius.circular(15),
              ),
              child: const Text(
                'This curve follows the whole-home simulation and estimates this appliance’s share. The current simulator has one voltage and one current input, so it does not measure each appliance separately.',
                style: TextStyle(
                  color: Color(0xFF48613C),
                  fontSize: 10,
                  height: 1.45,
                ),
              ),
            ),
            const SizedBox(height: 16),
            Row(
              children: [
                Expanded(
                  child: _detailMetric(
                    'NOW',
                    '${latestPower.toStringAsFixed(1)} W',
                  ),
                ),
                const SizedBox(width: 9),
                Expanded(
                  child: _detailMetric(
                    'AVERAGE',
                    '${averagePower.toStringAsFixed(1)} W',
                  ),
                ),
                const SizedBox(width: 9),
                Expanded(
                  child: _detailMetric(
                    'PEAK',
                    '${peakPower.toStringAsFixed(1)} W',
                  ),
                ),
              ],
            ),
            const SizedBox(height: 16),
            Container(
              padding: const EdgeInsets.fromLTRB(15, 15, 15, 13),
              decoration: BoxDecoration(
                color: Colors.white,
                borderRadius: BorderRadius.circular(20),
              ),
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Row(
                    children: [
                      const Expanded(
                        child: Text(
                          'Power over time',
                          style: TextStyle(
                            color: ink,
                            fontSize: 14,
                            fontWeight: FontWeight.w800,
                          ),
                        ),
                      ),
                      _rangeButton('Recent', false),
                      const SizedBox(width: 5),
                      _rangeButton('Session', true),
                    ],
                  ),
                  const SizedBox(height: 7),
                  Text(
                    '${timeLabel(selected.time)} · ${selected.watts.toStringAsFixed(1)} W',
                    style: const TextStyle(color: muted, fontSize: 10),
                  ),
                  const SizedBox(height: 8),
                  SizedBox(
                    height: 250,
                    width: double.infinity,
                    child: LayoutBuilder(
                      builder: (context, constraints) => GestureDetector(
                        behavior: HitTestBehavior.opaque,
                        onTapDown: (details) => selectPoint(
                          details.localPosition.dx - 48,
                          constraints.maxWidth - 60,
                        ),
                        onHorizontalDragUpdate: (details) => selectPoint(
                          details.localPosition.dx - 48,
                          constraints.maxWidth - 60,
                        ),
                        child: CustomPaint(
                          painter: _DetailedApplianceChartPainter(
                            values: chartPoints
                                .map((point) => point.watts)
                                .toList(growable: false),
                            color: widget.appliance.color,
                            selectedIndex: safeIndex,
                          ),
                          child: const SizedBox.expand(),
                        ),
                      ),
                    ),
                  ),
                  Row(
                    mainAxisAlignment: MainAxisAlignment.spaceBetween,
                    children: [
                      Text(
                        timeLabel(chartPoints.first.time),
                        style: const TextStyle(color: muted, fontSize: 9),
                      ),
                      Text(
                        timeLabel(chartPoints[chartPoints.length ~/ 2].time),
                        style: const TextStyle(color: muted, fontSize: 9),
                      ),
                      Text(
                        timeLabel(chartPoints.last.time),
                        style: const TextStyle(color: muted, fontSize: 9),
                      ),
                    ],
                  ),
                ],
              ),
            ),
            const SizedBox(height: 14),
            Row(
              children: [
                Expanded(
                  child: _detailMetric(
                    'ENERGY',
                    '${energy.toStringAsFixed(3)} kWh',
                  ),
                ),
                const SizedBox(width: 10),
                Expanded(
                  child: _detailMetric(
                    'EST. COST',
                    '₹${(energy * widget.tariffPerKwh).toStringAsFixed(2)}',
                  ),
                ),
              ],
            ),
          ],
        ),
      ),
    );
  }

  Widget _rangeButton(String label, bool session) => TextButton(
        onPressed: () => setState(() {
          showSession = session;
          selectedIndex = 0;
        }),
        style: TextButton.styleFrom(
          foregroundColor: showSession == session ? ink : muted,
          minimumSize: const Size(0, 30),
          padding: const EdgeInsets.symmetric(horizontal: 8),
          tapTargetSize: MaterialTapTargetSize.shrinkWrap,
        ),
        child: Text(
          label,
          style: const TextStyle(fontSize: 10, fontWeight: FontWeight.w700),
        ),
      );
  Widget _detailMetric(String label, String value) => Container(
        padding: const EdgeInsets.all(12),
        decoration: BoxDecoration(
          color: Colors.white,
          borderRadius: BorderRadius.circular(16),
        ),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Text(
              label,
              style: const TextStyle(
                color: muted,
                fontSize: 9,
                fontWeight: FontWeight.w700,
                letterSpacing: .5,
              ),
            ),
            const SizedBox(height: 6),
            FittedBox(
              fit: BoxFit.scaleDown,
              alignment: Alignment.centerLeft,
              child: Text(
                value,
                style: const TextStyle(
                  color: ink,
                  fontSize: 16,
                  fontWeight: FontWeight.w800,
                ),
              ),
            ),
          ],
        ),
      );
}

class _DetailedApplianceChartPainter extends CustomPainter {
  const _DetailedApplianceChartPainter({
    required this.values,
    required this.color,
    required this.selectedIndex,
  });
  final List<double> values;
  final Color color;
  final int selectedIndex;
  @override
  void paint(Canvas canvas, Size size) {
    if (values.isEmpty || size.isEmpty) return;
    const left = 48.0, right = 12.0, top = 8.0, bottom = 12.0;
    final plot = Rect.fromLTRB(
      left,
      top,
      size.width - right,
      size.height - bottom,
    );
    final maximum =
        values.fold<double>(1, (peak, value) => math.max(peak, value)) * 1.18;
    final gridPaint = Paint()
      ..color = const Color(0xFFE9ECE5)
      ..strokeWidth = 1;
    for (var row = 0; row <= 4; row++) {
      final y = plot.top + plot.height * row / 4;
      canvas.drawLine(Offset(plot.left, y), Offset(plot.right, y), gridPaint);
      final label = TextPainter(
        text: TextSpan(
          text: '${(maximum * (4 - row) / 4).toStringAsFixed(0)} W',
          style: const TextStyle(color: muted, fontSize: 9),
        ),
        textDirection: TextDirection.ltr,
      )..layout(maxWidth: left - 7);
      label.paint(canvas, Offset(0, y - label.height / 2));
    }
    final line = Path();
    final chartPoints = <Offset>[];
    for (var i = 0; i < values.length; i++) {
      final x = plot.left + plot.width * i / math.max(values.length - 1, 1);
      final y = plot.bottom - values[i] / maximum * plot.height;
      final point = Offset(x, y);
      chartPoints.add(point);
      if (i == 0) {
        line.moveTo(x, y);
      } else {
        line.lineTo(x, y);
      }
    }
    final area = Path.from(line)
      ..lineTo(plot.right, plot.bottom)
      ..lineTo(plot.left, plot.bottom)
      ..close();
    canvas.drawPath(
      area,
      Paint()
        ..shader = LinearGradient(
          begin: Alignment.topCenter,
          end: Alignment.bottomCenter,
          colors: [color.withValues(alpha: .42), color.withValues(alpha: .03)],
        ).createShader(plot),
    );
    canvas.drawPath(
      line,
      Paint()
        ..color = const Color(0xFF4C7851)
        ..strokeWidth = 2.7
        ..style = PaintingStyle.stroke
        ..strokeCap = StrokeCap.round
        ..strokeJoin = StrokeJoin.round,
    );
    final selected =
        chartPoints[selectedIndex.clamp(0, chartPoints.length - 1)];
    canvas.drawLine(
      Offset(selected.dx, plot.top),
      Offset(selected.dx, plot.bottom),
      Paint()
        ..color = ink.withValues(alpha: .22)
        ..strokeWidth = 1,
    );
    canvas.drawCircle(selected, 8, Paint()..color = Colors.white);
    canvas.drawCircle(selected, 5, Paint()..color = const Color(0xFF4C7851));
  }

  @override
  bool shouldRepaint(covariant _DetailedApplianceChartPainter oldDelegate) =>
      oldDelegate.values != values ||
      oldDelegate.selectedIndex != selectedIndex ||
      oldDelegate.color != color;
}

class _HistoryChartPainter extends CustomPainter {
  _HistoryChartPainter(this.readings);
  final List<DemoReading> readings;

  @override
  void paint(Canvas canvas, Size size) {
    final totals = List<double>.filled(24, 0);
    final counts = List<int>.filled(24, 0);
    for (final reading in readings) {
      final hour = reading.time.hour;
      totals[hour] += reading.power;
      counts[hour]++;
    }
    final averages = List<double>.generate(
      24,
      (i) => counts[i] == 0 ? 0 : totals[i] / counts[i],
    );
    final peak = averages
        .reduce((a, b) => a > b ? a : b)
        .clamp(1.0, double.infinity)
        .toDouble();

    final grid = Paint()
      ..color = const Color(0xFFEDEFEB)
      ..strokeWidth = 1;
    for (var i = 0; i < 4; i++) {
      final y = size.height * i / 3;
      canvas.drawLine(Offset(0, y), Offset(size.width, y), grid);
    }

    final line = Path();
    for (var i = 0; i < averages.length; i++) {
      final x = size.width * i / (averages.length - 1);
      final y =
          size.height * (1 - averages[i] / peak * .82) - size.height * .08;
      if (i == 0) {
        line.moveTo(x, y);
      } else {
        line.lineTo(x, y);
      }
    }
    final area = Path.from(line)
      ..lineTo(size.width, size.height)
      ..lineTo(0, size.height)
      ..close();
    canvas.drawPath(
      area,
      Paint()
        ..shader = const LinearGradient(
          begin: Alignment.topCenter,
          end: Alignment.bottomCenter,
          colors: [Color(0x668DBE73), Color(0x008DBE73)],
        ).createShader(Offset.zero & size),
    );
    canvas.drawPath(
      line,
      Paint()
        ..color = const Color(0xFF6D9E56)
        ..strokeWidth = 2.4
        ..style = PaintingStyle.stroke
        ..strokeCap = StrokeCap.round
        ..strokeJoin = StrokeJoin.round,
    );
  }

  @override
  bool shouldRepaint(covariant _HistoryChartPainter oldDelegate) =>
      !identical(oldDelegate.readings, readings);
}
