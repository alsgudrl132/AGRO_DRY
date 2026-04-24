import 'package:flutter/material.dart';

void main() {
  runApp(const MyApp());
}

class AppColors {
  static const primary = Color(0xFF1F2933);
  static const minibox = Color(0xFF374151);
  static const secondary = Color(0xFFE5E7EB);
  static const accent = Color(0xFF4B5563);
  static const check = Color(0xFF16A34A);
}

class MyApp extends StatelessWidget {
  const MyApp({super.key});

  @override
  Widget build(BuildContext context) {
    return const MaterialApp(
      home: MainScreen(),
    );
  }
}

class MainScreen extends StatefulWidget {
  const MainScreen({super.key});

  @override
  State<MainScreen> createState() => _MainScreenState();
}

class _MainScreenState extends State<MainScreen> {
  int _currentIndex = 0;

  final List<Widget> _pages = const [
    HomePage(),
    GraphPage(),
    SettingsPage(),
  ];

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      backgroundColor: AppColors.secondary,
      appBar: AppBar(
        backgroundColor: AppColors.primary,
        title: const Text(
          'AGRO DRY',
          style: TextStyle(color: AppColors.secondary),
        ),
      ),
      body: IndexedStack(
        index: _currentIndex,
        children: _pages,
      ),
      bottomNavigationBar: BottomNavigationBar(
        currentIndex: _currentIndex,
        onTap: (index) => setState(() => _currentIndex = index),
        backgroundColor: AppColors.primary,
        selectedItemColor: Color(0xFFE05A1C),
        unselectedItemColor: AppColors.secondary,
        items: const [
          BottomNavigationBarItem(icon: Icon(Icons.home), label: '홈'),
          BottomNavigationBarItem(icon: Icon(Icons.auto_graph), label: '그래프'),
          BottomNavigationBarItem(icon: Icon(Icons.settings), label: '옵션'),
        ],
      ),
    );
  }
}

class HomePage extends StatelessWidget {
  const HomePage({super.key});

  @override
  Widget build(BuildContext context) {
    return SingleChildScrollView(
      child: Column(
        children: [
          // 연결 상태
          Container(
            width: double.infinity,
            color: AppColors.primary,
            padding: const EdgeInsets.symmetric(vertical: 8),
            child: const Row(
              children: [
                SizedBox(width: 14),
                Icon(Icons.circle, color: AppColors.check),
                SizedBox(width: 6),
                Text('연결됨, 2초 전 업데이트',
                    style: TextStyle(color: AppColors.check)),
              ],
            ),
          ),

          // 현재 온도
          Container(
            width: double.infinity,
            margin: const EdgeInsets.fromLTRB(16, 16, 16, 8),
            padding: const EdgeInsets.all(16),
            decoration: BoxDecoration(
              color: const Color(0xFF2A3342),
              borderRadius: BorderRadius.circular(16),
            ),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                const Text('현재 온도', style: TextStyle(color: Colors.white70)),
                const SizedBox(height: 8),
                const Text(
                  '43.2°C',
                  style: TextStyle(
                    color: Colors.white,
                    fontSize: 32,
                    fontWeight: FontWeight.bold,
                  ),
                ),
                Row(
                  children: [
                    Expanded(child: CurrentTempMiniBox(title: '목표', value: '50°C')),
                    Expanded(child: CurrentTempMiniBox(title: '차이', value: '-6.8°C')),
                    Expanded(child: CurrentTempMiniBox(title: '상태', value: '가열중')),
                  ],
                ),
              ],
            ),
          ),

          // 습도 + 가동시간
          Row(
            children: [
              Expanded(
                child: Container(
                  margin: const EdgeInsets.fromLTRB(16, 0, 4, 8),
                  padding: const EdgeInsets.all(16),
                  decoration: BoxDecoration(
                    color: const Color(0xFF2A3342),
                    borderRadius: BorderRadius.circular(16),
                  ),
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: const [
                      Text('습도', style: TextStyle(color: Colors.white70)),
                      SizedBox(height: 8),
                      Text('38%',
                          style: TextStyle(
                              color: Colors.white,
                              fontSize: 32,
                              fontWeight: FontWeight.bold)),
                    ],
                  ),
                ),
              ),
              Expanded(
                child: Container(
                  margin: const EdgeInsets.fromLTRB(4, 0, 16, 8),
                  padding: const EdgeInsets.all(16),
                  decoration: BoxDecoration(
                    color: const Color(0xFF2A3342),
                    borderRadius: BorderRadius.circular(16),
                  ),
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: const [
                      Text('가동 시간', style: TextStyle(color: Colors.white70)),
                      SizedBox(height: 8),
                      Text('4h 22m',
                          style: TextStyle(
                              color: Colors.white,
                              fontSize: 32,
                              fontWeight: FontWeight.bold)),
                    ],
                  ),
                ),
              ),
            ],
          ),

          // 목표 온도 설정
          Container(
            margin: const EdgeInsets.fromLTRB(16, 0, 16, 8),
            padding: const EdgeInsets.all(16),
            decoration: BoxDecoration(
              color: const Color(0xFF2A3342),
              borderRadius: BorderRadius.circular(16),
            ),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Row(
                  mainAxisAlignment: MainAxisAlignment.spaceBetween,
                  children: const [
                    Text('목표 온도 설정',
                        style: TextStyle(color: Colors.white70, fontSize: 12)),
                    Text('50°C',
                        style: TextStyle(
                            color: AppColors.secondary,
                            fontSize: 20,
                            fontWeight: FontWeight.bold)),
                  ],
                ),
                const SizedBox(height: 12),
                Row(
                  children: [
                    Expanded(
                      child: OutlinedButton(
                        onPressed: () {},
                        style: OutlinedButton.styleFrom(
                          foregroundColor: const Color(0xFF5B8FFF),
                          side: BorderSide(
                              color: const Color(0xFF5B8FFF).withOpacity(0.4)),
                          backgroundColor: AppColors.minibox,
                          shape: RoundedRectangleBorder(
                              borderRadius: BorderRadius.circular(10)),
                          padding: const EdgeInsets.symmetric(vertical: 14),
                        ),
                        child: const Text('−',
                            style: TextStyle(
                                fontSize: 20, color: Color(0xFF5B8FFF))),
                      ),
                    ),
                    const SizedBox(width: 12),
                    Expanded(
                      child: OutlinedButton(
                        onPressed: () {},
                        style: OutlinedButton.styleFrom(
                          foregroundColor: const Color(0xFFE05A1C),
                          side: BorderSide(
                              color: const Color(0xFFE05A1C).withOpacity(0.4)),
                          backgroundColor: AppColors.minibox,
                          shape: RoundedRectangleBorder(
                              borderRadius: BorderRadius.circular(10)),
                          padding: const EdgeInsets.symmetric(vertical: 14),
                        ),
                        child: const Text('+',
                            style: TextStyle(
                                fontSize: 20, color: Color(0xFFE05A1C))),
                      ),
                    ),
                  ],
                ),
              ],
            ),
          ),
        ],
      ),
    );
  }
}

class GraphPage extends StatelessWidget {
  const GraphPage({super.key});

  @override
  Widget build(BuildContext context) {
    return const Center(
      child: Text('그래프', style: TextStyle(color: AppColors.primary)),
    );
  }
}

class SettingsPage extends StatelessWidget {
  const SettingsPage({super.key});

  @override
  Widget build(BuildContext context) {
    return const Center(
      child: Text('옵션', style: TextStyle(color: AppColors.primary)),
    );
  }
}

class CurrentTempMiniBox extends StatelessWidget {
  final String title;
  final String value;

  const CurrentTempMiniBox({super.key, required this.title, required this.value});

  @override
  Widget build(BuildContext context) {
    return Container(
      padding: const EdgeInsets.only(top: 16, bottom: 16, left: 24, right: 24),
      margin: const EdgeInsets.only(top: 16, right: 15),
      decoration: BoxDecoration(
        color: AppColors.minibox,
        borderRadius: BorderRadius.circular(12),
      ),
      child: Column(
        children: [
          Text(title, style: const TextStyle(color: AppColors.secondary)),
          Text(value, style: const TextStyle(color: AppColors.secondary)),
        ],
      ),
    );
  }
}