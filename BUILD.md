# Windows x64 빌드

CMake 3.22 이상, Windows SDK를 포함한 Visual Studio C++ 데스크톱 도구 또는 LLVM-MinGW UCRT x64, 설치판 생성용 NSIS 3.x를 준비합니다. 자동 GUI 검사와 벤치마크는 Python 3.11 이상 표준 라이브러리를 사용합니다. Python은 배포 프로그램에 포함되지 않습니다.

## Visual Studio

프로젝트 루트에서 PowerShell로 실행합니다.

```powershell
$nsis = "${env:ProgramFiles(x86)}\NSIS\makensis.exe"
cmake -S . -B build -A x64 "-DNSIS=$nsis"
cmake --build build --config MinSizeRel --parallel
ctest --test-dir build -C MinSizeRel --output-on-failure
python -X utf8 tests/gui.py build/MinSizeRel/JITNotepad.exe
cmake --build build --config MinSizeRel --target installer
```

## LLVM-MinGW

LLVM-MinGW의 bin, Ninja, CMake, makensis.exe가 PATH에 있어야 합니다. 위와 다른 빌드 폴더를 사용합니다.

```powershell
cmake -S . -B build-llvm -G Ninja -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_RC_COMPILER=windres -DCMAKE_BUILD_TYPE=MinSizeRel
cmake --build build-llvm
ctest --test-dir build-llvm -V
python -X utf8 tests/gui.py build-llvm/JITNotepad.exe
cmake --build build-llvm --target installer
python -B tests/benchmark.py build-llvm/JITNotepad.exe
Get-FileHash build-llvm/JITNotepad*.exe -Algorithm SHA256
```

빌드 후 실행 파일과 설치 프로그램은 같은 출력 폴더에 있습니다. NSIS를 나중에 설치했다면 CMake 구성을 다시 실행합니다. 테스트용 tests.exe는 배포하지 않습니다. MSVC에서는 정적 CRT를, LLVM-MinGW에서는 정적 C++ 라이브러리와 Windows 내장 UCRT를 사용합니다. 빌드 시각과 컴파일러에 따라 해시는 달라질 수 있습니다.

## 소스 구성

| 경로 | 역할 |
|---|---|
| src/main.cpp | 창 수명, 단축키, 메뉴 명령, 프로세스 진입점 |
| src/view.cpp | 설정, 테마, DPI, 메뉴, 상태 표시줄과 문단 위치 |
| src/dialogs.cpp | 인코딩, 줄 이동, 연결 설정, 검색과 치환 |
| src/document.cpp | RichEdit 스트림 입출력, 수정 확인, 문서 전환 |
| src/file.cpp | 변환, 유효성 검사, 외부 변경 확인과 파일 교체 |
| src/shell.cpp | 경로 처리와 사용자 단위 Windows 등록 |
| assets/ | 매니페스트, 리소스, 아이콘, 글꼴과 OFL |
| setup.nsi | 현재 사용자 설치와 제거 |
| tests/ | 격리된 레지스트리 검사, 파일·GUI 검사, 벤치마크 |

CTest는 임시 파일과 테스트 프로세스에만 매핑된 HKCU 하위 키를 사용합니다. GUI 테스트는 임시 폴더에 복사한 EXE의 창을 제어합니다. 설치판 검증은 기존 등록이 없는 별도 사용자 환경에서 수행하세요. 설치 전후의 시작 메뉴, 설치된 앱, 연결 후보와 기본 앱을 비교하고 설치 폴더에 둔 테스트 문서가 제거 이후에도 남는지 확인합니다.
