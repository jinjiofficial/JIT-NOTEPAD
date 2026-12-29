# JIT NOTEPAD

**JUST TEXT. NOTHING ELSE.**

Windows 10·11 x64용 한글·영어 텍스트 편집기입니다. 문서마다 별도 창이 열립니다. Windows의 유니코드 RichEdit 컨트롤을 사용하며 계정, 세션 복원, 광고, 자동 업데이트, 백그라운드 서비스가 없습니다.

[Windows x64 다운로드](https://github.com/jinjiofficial/JIT-NOTEPAD/releases/tag/v1.0.0) · [빌드](BUILD.md) · [성능과 검증 범위](BENCHMARK.md) · [변경 이력](CHANGELOG.md)

## 시작하기

| 파일 | 사용 방법 |
|---|---|
| `JITNotepad.exe` | 쓰기 가능한 폴더에 두고 바로 실행합니다. 설정은 같은 폴더의 `JITNotepad.ini`에 저장합니다. |
| `JITNotepad-Setup.exe` | 현재 사용자의 프로그램 폴더와 시작 메뉴에 설치합니다. 바탕 화면 바로 가기와 .txt 연결 프로그램 등록을 선택할 수 있습니다. |
| `SHA256SUMS.txt` | PowerShell에서 `Get-FileHash .\JITNotepad.exe -Algorithm SHA256` 등으로 해당 파일의 해시를 대조합니다. |

별도의 런타임 설치가 필요 없습니다. 두 파일은 코드 서명이 없으므로 Windows가 알 수 없는 게시자로 표시할 수 있습니다. 설치판의 설정 위치는 `%LOCALAPPDATA%\JIT STUDIO\JIT NOTEPAD\JITNotepad.ini`입니다. 설치판을 제거하려면 앱을 닫고 Windows 설정의 설치된 앱에서 JIT NOTEPAD를 제거합니다. 개인 설정 파일은 유지됩니다.

## 파일 연결

1. **파일 → 연결 프로그램 등록**에서 원하는 확장자를 클릭해 선택합니다. 탐색기 우클릭 메뉴는 선택 사항입니다.
2. **파일 → Windows 기본 앱 설정**을 열어 확장자별 기본 앱을 직접 선택합니다. 등록 자체는 기본 앱을 바꾸지 않습니다.
3. 포터블 파일의 위치를 옮길 때는 먼저 같은 대화상자에서 등록을 해제하고 새 경로에서 다시 등록합니다. 포터블판과 설치판은 같은 사용자 등록 이름을 공유합니다.

```powershell
.\JITNotepad.exe "C:\Notes\오늘 할 일.txt" "C:\Notes\개발 기록.md"
```

여러 경로를 넘기면 문서마다 독립된 프로세스와 창이 생깁니다. `.cmd`, `.ps1`, `.js` 등은 텍스트로 읽습니다. 등록 목록의 31개 확장자 외에도 **모든 파일**로 일반 텍스트를 열 수 있습니다.

## 편집

| 작업 | 키 |
|---|---|
| 새 문서 / 새 창 / 열기 | Ctrl+N / Ctrl+Shift+N / Ctrl+O |
| 저장 / 다른 이름으로 저장 | Ctrl+S / Ctrl+Shift+S |
| 실행 취소 / 다시 실행 | Ctrl+Z / Ctrl+Y 또는 Ctrl+Shift+Z |
| 잘라내기 / 복사 / 붙여넣기 / 전체 선택 | Ctrl+X / Ctrl+C / Ctrl+V / Ctrl+A |
| 찾기 / 다음 / 이전 | Ctrl+F / F3 / Shift+F3 |
| 바꾸기와 모두 바꾸기 / 줄 이동 / 시간과 날짜 | Ctrl+H / Ctrl+G / F5 |
| 확대 / 축소 / 원래 배율 | Ctrl++ / Ctrl+- / Ctrl+0 또는 Ctrl+휠 |
| 창 닫기 | Ctrl+W 또는 Alt+F4 |

**보기**에서 한국어·English, 시스템·라이트·다크 테마, 글꼴, 자동 줄바꿈과 상태 표시줄을 선택합니다. 다크 모드에서 편집 영역과 상태 표시줄은 어두워집니다. 창 제목은 지원되는 Windows 버전에서 적용되고 기본 메뉴와 대화상자 색은 운영체제를 따릅니다. 열 번호는 UTF-16 코드 단위 기준입니다.

## 문서를 안전하게 다루기

- 새 문서는 UTF-8과 CRLF를 사용합니다. BOM이 있으면 우선 적용하고 그 외에는 UTF-8을 엄격하게 검사합니다. 자동 판별이 어렵거나 다른 문자로 보이면 **파일 → 인코딩 지정 열기**에서 CP949, 시스템 ANSI, UTF-16 LE·BE 등을 선택합니다. ANSI는 PC 설정에 따라 달라집니다.
- **다른 이름으로 저장**에서 인코딩과 CRLF·LF·CR을 선택합니다. 혼합 줄바꿈은 기존 순서대로 유지합니다. 줄바꿈 개수가 바뀌면 통일할 형식을 확인합니다. 선택한 코드 페이지로 손실 없이 저장할 수 없는 경우 UTF-8을 선택하세요.
- 저장할 때 같은 폴더에 임시 파일을 쓰고 디스크로 플러시합니다. 파일 ID·크기·수정 시각을 확인한 후 기존 파일에는 `ReplaceFileW`를 사용합니다. 읽기 전용 파일, 재분석 지점 또는 잠긴 경로는 다른 위치로 저장하세요. 실패 시 표시되는 백업 경로가 있다면 복구를 위해 보관하세요.
- 파일 크기 상한은 입출력 각각 **128 MiB**입니다. 16 MiB 초과 파일을 열기 전에 확인합니다. NUL이 들어간 바이너리, 잘못된 유니코드 또는 편집기가 정확히 재현할 수 없는 텍스트는 거부합니다. 대용량이나 매우 긴 한 줄은 처리 중 창이 잠시 응답하지 않을 수 있습니다.
- 프로그램은 창 위치와 크기, 테마, 언어, 글꼴과 크기, 줄바꿈·상태 표시줄 설정만 기록합니다. 앱 자체 최근 문서 목록과 문서 복구본은 없습니다. 네트워크 통신이나 원격 분석 코드가 없습니다. 사용자가 네트워크 드라이브를 직접 열면 Windows의 파일 시스템이 해당 경로에 접근합니다.

## English

JIT NOTEPAD is a native x64 plain-text editor for Windows 10 and 11. Run the portable executable or install per user. Choose **보기 → English** to switch languages. Use **File → Open with encoding** for legacy text, **Save as** to change encoding or line endings, and **Register file types** to offer the editor in Open with. Only Windows Settings can grant the default association. Files are limited to 128 MiB, and unsupported conversions are rejected. See [benchmarks](BENCHMARK.md) for measured performance and limitations.

## 라이선스와 디자인

코드는 [MIT](LICENSE)입니다. [JIT FORM](https://github.com/jinjiofficial/JIT-Form)의 공식 [심벌](assets/mark.svg)과 Cyan `#06B6D4`, 6px 단위 간격을 사용합니다. [JIT Sans Regular](https://github.com/jinjiofficial/JIT-Sans)는 [SIL OFL 1.1](assets/OFL.txt)에 따라 원본 그대로 프로그램에 내장했습니다. 시스템 전체에 글꼴을 설치하지 않습니다. 라이선스는 **도움말 → JIT NOTEPAD 정보**에서도 확인할 수 있습니다.

**JIT STUDIO — BUILT WITH AI. INSPIRED BY HUMANITY.**
