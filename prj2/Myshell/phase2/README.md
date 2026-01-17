## Phase 2

### 컴파일 및 실행 방법

make를 입력해 컴파일하고 ./myshell을 입력해 실행
shell.c, shell.h 파일 외에 CS:APP에서 제공하는 csapp.c, csapp.h 파일을 준비해야 합니다.

### 조작 방법

기본적인 linux shell 명령어를 실행할 수 있습니다.

* cd (directory): 디렉토리 이동 (-: 이전 방문한 디렉토리, ~: 홈 디렉토리)
* ls: 파일 목록 출력
* mkdir, rmdir: 폴더 생성 및 삭제
* touch, cat, echo (filename): 파일 생성, 읽기, 출력
* exit: 셸 종료

파이프 문자 '|'를 통해 파이프라인 기능을 지원합니다.
커맨드를 '|'로 연결하면 다음 명령어가 이전 명령어의 결과를 입력으로 받도록 할 수 있습니다.
파이프 문자 '|' 앞뒤로 띄어쓰기가 없더라도 파이프라인이 연결됩니다.

* grep {string}: 입력 문자열에서 string을 포함한 라인을 출력합니다.
* grep "{string}", '{string}': 공백을 포함한 문자를 검색할 수 있습니다.

csapp.{c,h}
        CS:APP3e functions