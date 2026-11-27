# mGBA（ボタン付き）

porymap-ja の「ROM で遊ぶ」で開く、ゲーム画面の下にボタンの列を足した mGBA です。

- 元: mGBA 0.10.5（https://github.com/mgba-emu/mgba のタグ `0.10.5`。porymap-ja では git submodule の `third_party/mgba`）
- ライセンス: Mozilla Public License 2.0（`third_party/mgba/LICENSE`）。変えたファイル・足したファイルにも MPL-2.0 の頭書きを残し、変えたことを書いています。

## 変えた所（`mgba-buttons.patch`）

- `src/platform/qt/ButtonBar.cpp`・`ButtonBar.h`（足した）: ゲーム画面の下のボタンの列。
  一時停止・リセット・早送り（一回押すと入、もう一回で切。メニューの「Fast forward」と同じ。Tab を押しているあいだの早送りは元のまま）・音を消す・音量・
  スクショと録画の大きさ（「1倍 2倍 3倍 4倍」の並んだボタン）・スクショ・録画の形式（「MP4 GIF」）・録画。
  アイコンは QPainter で描きます（絵の部品を使わない）。
  - 4 つのまとまり:［一時停止・リセット・早送り］［音を消す・音量］…［1倍〜4倍｜スクショ］［MP4 GIF｜録画］。
    デザインは ui-ux-pro-max のスキルの決まり（アイコンは 1 つの大きさと線の太さ、選んだ状態は色だけで分けない、押せないときははっきり弱める、
    明るい表示と暗い表示のそれぞれで字 4.5:1・ボタンの境 3:1 以上）にそろえた。決まりの値は `ShotStyle.h` の `BarTheme` などにまとめてある。
    - まとまりは、高さ 32px・角 8px・1px の枠の「トラック」。中のボタンは高さ 26px・角 6px で、枠から 2px、あいだも 2px。
      アイコンだけのボタンは幅 30px で、18px のアイコンを真ん中に置く（字の場所をとらない）。まとまりのあいだは 12px。
      ひとつのまとまりの中の別の部分（倍率とスクショ、形式と録画）は、細い仕切りの線で分ける。
    - 入のボタン（一時停止・早送り・音を消す）と選んだものは、青い地（#2563eb。白い字で 5.2:1）と白いアイコン・太字。
      押せないときは、アイコンと字を薄くする（選んであるものは薄い青のまま、どれを選んでいるか分かる）。
    - macOS の明るい表示・暗い表示に合わせて色を変える（切りかえたときも追う）。確かめ用に `MGBA_BUTTONS_THEME=light|dark` で決められる。
    - 録画のボタンは、待っているときは赤い丸だけ（真ん中）。録画中は赤い地に止める印と時間、書き出し中は灰色の地に「書き出し中…」。
  - 倍率はポップアップのメニューをやめ、4 つの並んだボタン（セグメント）にした（macOS のネイティブのメニューで字が切れたため）。
    1 つの幅は、太字の字の幅（フォントではかる）＋両側 10px。選んでいるものは青い地と太字で、色だけで分けない。
  - 窓は、ボタンの列より細くならない（列がつぶれてボタンが重ならないように。録画中にいちばん広くなる「書き出し中…」の幅も入れておくので、
    録画のあいだに窓の大きさは変わらない）。2 倍の窓（480px）のときは、窓が列の幅（約 720px）まで広がり、ゲームの絵は真ん中に出る。
- `src/platform/qt/ScaleSegments.cpp`・`ScaleSegments.h`（足した）: 並んだボタンの選び（`ChoiceSegments`）と、その上の倍率（`ScaleSegments`。
  ボタンの列と大きなプレビューで使う）。録画の形式「MP4 GIF」も同じ見た目。
- `src/platform/qt/ScreenRecorder.mm`・`ScreenRecorder.h`（足した。macOS だけ）: 録画のボタン。元の「Record A/V」「Record GIF/WebP/APNG」のダイアログを
  出さずに、すぐ録る。
  - 元の mGBA の録画は FFmpeg を使うが、この版は FFmpeg を入れていない（Homebrew の FFmpeg 9 は mGBA 0.10.5 と合わず、部品もとても多い）。
    そのかわり、macOS にもとからある AVFoundation（MP4。H.264 と AAC）と ImageIO（GIF）で書く。外の部品は増えない。
  - 押すと録画が始まり、もう一度押すと止まる。録画中のボタンは赤い地（#dc2626。白い字で 4.8:1）に止める印と録った時間（「1:20」）。
    ファイルを書いているあいだは灰色の「書き出し中…」で、押せない。録画中と書き出し中は、形式を変えられない。
  - 形式は「MP4 GIF」の並んだボタンで選び、設定（`qt.ini` の `porymapRecordFormat`）に覚える。大きさは、スクショの倍率（1〜4 倍、最近傍）と同じ。
  - 絵と音は、コア（mAVStream）からもらう。なので、ファイルの時間はゲームの時間で、早送りや一時停止で速さは変わらない。
    早送りでエンコードが追いつかないときは、絵を飛ばす（前の絵が長く出る）。音は飛ばさない。
  - MP4 の音は、コアの音（32768 Hz）を 48000 Hz にして AAC で入れる。「音を消す」が入のときは、コアが無音を作るので、ファイルも無音になる。
  - GIF は 3 コマに 1 つ（約 20 コマ／秒。GIF の時間は 1/100 秒刻みのため）で、音はない。絵をメモリに持つので、60 秒で自動で止まる。
  - 保存先はスクショの「保存」と同じデスクトップ（`MGBA_BUTTONS_SAVE_DIR` があればそこ）。名前は `mGBA_<YYYYMMDD>-<HHMMSS>.mp4`
    （2〜4 倍は `_2x` など、GIF は `.gif`）。書いているあいだは一時フォルダに置き、できてからデスクトップへ動かす。
  - 止めると、スクショと同じく画面の左下にサムネイルを出す（最後のコマに、左下の「▷ 0:12 · MP4」の札）。
    カーソルを当てると「Finder で表示」「コピー」。「コピー」はファイルそのもの（Finder でコピーしたのと同じ。Finder・メッセージ・Slack などに
    貼れる）。クリックすると、いつものアプリ（QuickTime Player など）で再生する。ドラッグでファイルを渡せる。
  - 録画中に窓を閉じたりゲームを止めたりしても、そこまでを保存する。
- `src/platform/qt/ShotStyle.h`（足した）: ボタンの列・倍率・サムネイルで共通の色と大きさ（4px 刻み、字は 13px など）。
- `src/platform/qt/LineIcon.cpp`・`LineIcon.h`（足した）: ボタンとサムネイルの白い線のアイコン（porymap-ja の SVG と同じ形）。
- `src/platform/qt/ShotThumbnail.cpp`・`ShotThumbnail.h`・`ShotPreview.cpp`（足した。録画のサムネイルもここ）: CleanShot 風のスクショのサムネイルと大きなプレビュー（porymap-ja の
  `src/ui/shotthumbnail.cpp`・`mgbashotpreview.cpp` を Qt5 に合わせて写したもの）。
  - スクショ（カメラのボタン・F12・メニュー）を撮ると、画面の左下に、暗い半透明の角丸の板と影で出す。
    - 画面は、mGBA の窓がいちばん多く重なる画面。分からなければマウスのある画面、それも無ければメインの画面（`ShotPlacement.h`）。
    - 場所は、その画面の使える部分（visibleFrame。メニューバーと Dock を除く）の左下から 16px 内側。窓の大きさや位置にはよらない。
    - サムネイルはふちなしの Tool の窓で、フォーカスを取らない（ゲームのキーは止まらない）。macOS では、どのスペースにも
      （フルスクリーンのスペースにも）出し（CanJoinAllSpaces・FullScreenAuxiliary）、レベルは NSStatusWindowLevel + 1。
      押してもアプリを前に出さない（非アクティブ化パネル）。ほかのアプリが前にいても隠れない。
  - コピー・保存・ドラッグ・大きなプレビューのボタンで渡す絵は、ボタンの列で選んだ大きさ（1〜4 倍、最近傍で拡大）。
    選んだ大きさは設定（`qt.ini` の `porymapShotScale`）に覚える。サムネイルの見た目の大きさは変わらない。
    スクショのファイル自体は元の大きさのまま。
  - カーソルを当てると、絵を暗くして、まん中に字つきの「コピー」「保存」（高さ 32px）、左上に閉じる、右上にドラッグの
    つまみ（28px の丸）を出す。字の幅はフォントではかってボタンの幅にするので、切れない。絵がせまいときは縦に並べる。
    6 秒でうすれて消える（カーソルを当てているあいだは消えない）。続けて撮ると上へ積む（窓に入る数まで、最大 5）。
  - 「保存」はダイアログを出さずにデスクトップ（`QStandardPaths::DesktopLocation`）へすぐ書く。名前は
    `mGBA_<YYYYMMDD>-<HHMMSS>.png`（2〜4 倍は `_2x` などが付く）。同じ名前があれば `_2`、`_3`… を付ける。
    書けなければ理由を出し、サムネイルは残す。確かめ用に、環境変数 `MGBA_BUTTONS_SAVE_DIR` で保存先を変えられる。
  - コピーか保存をしたら、チェックの印と「コピーしました」（大きさ）・「デスクトップに保存しました」（ファイル名）を
    1.2 秒出して、うすれて閉じる。ドラッグで外へ出したときは閉じない。
  - クリックすると、大きなプレビューを出す（ドットがぼやけない整数倍）。名前と、コピー・保存で渡す大きさ、倍率の並んだボタン
    （ボタンの列と同じ設定）、「コピー」「保存」、閉じるが並ぶ。コピー・保存を押すと、プレビューはすぐ閉じ、サムネイルに
    知らせを出して閉じる。Esc で閉じ、⌘C でコピー、⌘S で保存。
  - スクショのファイル自体は、元の mGBA と同じ場所・同じ名前で保存する。
- `src/platform/qt/CleanShot.mm`・`CleanShot.h`（足した。macOS だけ）: CleanShot X が入っていれば、スクショ（PNG）と録画（MP4）を
  CleanShot X 本体の Quick Access Overlay に出す（自前の左下のサムネイルは出さない）。
  - 使うのは CleanShot X の公式の URL スキーム API（https://cleanshot.com/docs-api）の
    `cleanshot://add-quick-access-overlay?filepath=<絶対パス（URL エンコード）>`（PNG・JPEG・MP4。CleanShot 3.8.1 から）。
  - `cleanshot://` を開くアプリを NSWorkspace で探し、版が 3.8.1 より古ければ使わない。開くときは mGBA を前のままにする（ゲームのキーは止まらない）。
  - スクショは、ボタンの列の倍率が 1 倍ならスクショのファイルそのもの、2〜4 倍なら最近傍で拡大した写しを一時フォルダ
    （`$TMPDIR/mgba-buttons-cleanshot/`）に書いて渡す（CleanShot のコピー・保存で、選んだ大きさになる）。
  - GIF の録画は CleanShot が扱えないので、今までどおり自前のサムネイル。
  - CleanShot X が無い・古い・開けないときは、今までどおり自前のサムネイルを出す。
  - 確かめ用: `MGBA_BUTTONS_CLEANSHOT=off`（無いことにする）、`MGBA_BUTTONS_CLEANSHOT_LOG=<ファイル>`（あることにして、開くかわりに URL を書く）。
  - porymap-ja の「ROM で遊ぶ」でこの mGBA を開いたときは、Porymap はスクショのフォルダを見張らない（二重に出さない）。
- `src/platform/qt/ShotPlacement.h`（足した）: サムネイルを置く画面と場所を決める計算（確かめ用の手順からも使う）。
- `src/platform/qt/PorymapFloat.mm`・`PorymapFloat.h`（足した。macOS だけ）: Porymap の上に出す。サムネイルの窓の設定（`makeOverlay`）もここ。
  - 「Tools」→「Keep above Porymap」が入のとき、前のアプリが porymap-ja（`com.pret.porymap-ja`）かこの mGBA のあいだだけ浮かせる。
    ほかのアプリが前に来たら、元に戻す（ほかのアプリの上には出さない）。
  - Porymap から開いたとき（環境変数 `PORYMAP_JA_FLOAT=1`）は、この設定を入にして保存する。次からは、mGBA がすでに開いていても、
    環境変数が無くても効く。ふつうに開いて設定が切のときは、元の mGBA と同じ動き。
  - 浮かせているあいだは、collectionBehavior に CanJoinAllSpaces と FullScreenAuxiliary を足し（MoveToActiveSpace は外す）、
    level を NSFloatingWindowLevel にする。
  - Porymap がフルスクリーンかどうかは、mGBA の側で窓の一覧（CGWindowListCopyWindowInfo）から判定する。
    Porymap の pid のレイヤー 0 の窓が、画面ひとつとぴったり同じ大きさなら、フルスクリーンとみなす。
  - Porymap がフルスクリーンのとき（`PORYMAP_JA_FULLSCREEN=1` も目安に使う）は、次のようにする。
    - アクセサリーのアプリにし（Dock のアイコンとメニューバーが消える）、level を NSStatusWindowLevel にする。
    - 窓を orderOut してから orderFrontRegardless で出しなおし、いまのスペースに入れる（mGBA を前のアプリにしない）。
    - ふつうのアプリの窓は、ほかのアプリのフルスクリーンのスペースに出せないため。
  - 前のアプリが mGBA 自身になったときは、最後に見た Porymap の状態を引きつぐ（窓がスペースを飛ばないように）。
    Porymap が前のままフルスクリーンを切りかえたときも、スペースの切りかわりの通知で見なおす。
  - Porymap は `PORYMAP_JA_RECT=x,y,幅,高さ`（Porymap の窓の位置）も渡す。最初にゲームを始めたとき、Porymap の窓の右上に置く。
- `src/platform/qt/Window.cpp`・`Window.h`: ボタンの列を窓の下に置き、各ボタンをメニューと同じ動きにつなぐ。
  - スクショのボタン: 「Take screenshot」（F12）と同じです。元の mGBA と同じ場所・同じ名前（`<ROM名>-<番号>.png`）で保存します。
  - 音・音量: 設定の `mute`・`volume` と同じです。
  - 「Take screenshot」のあとにサムネイルを出す。「Tools」に「Keep above Porymap」を足す。
  - 確かめ用: 環境変数 `MGBA_BUTTONS_SELFTEST=<フォルダ>` があるときだけ、6 秒後に次のことをして閉じます。
    窓の絵を保存し、ボタンの状態と、Porymap の上に出す判定を出し、スクショのボタンを押す。
    そのあと、サムネイル・カーソルを当てたとき・大きなプレビューの絵と位置を出す。
    1〜4 倍それぞれでコピー・保存した絵（`copy_<n>x.png`・`scales/`）も出す（設定の倍率も書きかわる）。
    倍率のボタン・「コピー」「保存」の字の幅がボタンに収まるか（フォントではかった幅と、実際に描くフォント）、
    プレビューとサムネイルのコピー・保存で閉じるか、保存の名前が重ならないかも出す（`ShotSelfTest.cpp`）。
    `MGBA_BUTTONS_THUMB_IDLE_MS` で、サムネイルが消えるまでの時間を短くできます。
  - 録画の確かめ用: 環境変数 `MGBA_BUTTONS_RECORD_TEST=<フォルダ>` があるときだけ、4 秒後にボタンで MP4 と GIF を 1 つずつ録り
    （`MGBA_BUTTONS_RECORD_MS` ミリ秒ずつ。ふだんは 3000）、ボタンの列（録画前・録画中・書き出し中）とサムネイル（ふだん・カーソル・コピーのあと）の
    絵を出し、字が切れないか、コピーでファイルが渡るかを出して閉じます（`RecordSelfTest.cpp`）。
    明るい表示と暗い表示のボタンの列（待ち・録画中・書き出し中・ゲームなし）の絵も出し、どのボタンもアイコンと字が真ん中にあるか
    （ずれ 1px 以内）を出します。`MGBA_BUTTONS_LOOK_ONLY=1` なら、見た目だけ確かめて録画はしません。
  - 確かめでスピーカーを使わない: 環境変数 `MGBA_BUTTONS_NO_SPEAKER=1` のときは、音の出口を開かない（コアは音を作るので、録画には音が入る）。
    音を受けとる所がないので、`-C audioSync=0` といっしょに使う。例:
    `XDG_CONFIG_HOME=<フォルダ> MGBA_BUTTONS_RECORD_TEST=<フォルダ> MGBA_BUTTONS_SAVE_DIR=<フォルダ> MGBA_BUTTONS_NO_SPEAKER=1 QT_QPA_PLATFORM=offscreen mGBA -C audioSync=0 <ROM>`
- `src/platform/qt/CMakeLists.txt`: 足したファイルをつなぐ（`PorymapFloat.mm`・`ScreenRecorder.mm` は macOS だけ、`-fobjc-arc`、
  AppKit・AVFoundation・CoreMedia・CoreVideo・ImageIO・CoreGraphics。どれも macOS にもとからある）。

それ以外のメニュー・設定・動きは元の mGBA のままです。設定のフォルダ（`~/.config/mgba`）は、いつもの mGBA と共有します（同じ 0.10.5 なので、書く設定も同じです）。
「更新を確かめる」は元の mGBA の機能のままです。使うと公式の mGBA に置きかわるおそれがあるので、使わないでください。

## 作り方（macOS）

```sh
git submodule update --init --depth 1 third_party/mgba
brew install qt@5      # keg-only。台本の中だけで CMAKE_PREFIX_PATH で指す（PATH やリンクは変えない）
sh third_party/mgba-buttons/build_mgba_buttons.sh
```

- 台本の流れ: submodule を `third_party/mgba-buttons-build/src` に写す → patch を当てる → CMake で作る。
- 外の部品は、Qt5・libpng・zlib と、macOS の SQLite だけを使います。SDL・FFmpeg・libzip・Lua は使いません。
  録画は FFmpeg のかわりに macOS の AVFoundation・ImageIO を使います（元の「Record A/V」「Record GIF」のメニューは、FFmpeg がないので出ません）。
- できたものは `third_party/mgba-buttons-build/dist/mGBA（ボタン付き）.app` です。
  - Qt5 の部品と libpng などを中に入れ（qt@5 の macdeployqt。足りない部品も台本で補って確かめます）、ad-hoc で署名します。
  - バンドル ID は `com.pret.porymap-ja.mgba-buttons`、名前は「mGBA（ボタン付き）」です。
- `/Applications/mGBA（ボタン付き）.app` に置くと、porymap-ja の「ROM で遊ぶ」で使われます。いつもの `/Applications/mGBA.app` は上書きしません。
