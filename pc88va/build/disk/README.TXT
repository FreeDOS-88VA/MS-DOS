PC-88VA 用 日本語 MS-DOS 4.00 プレビュー

MIT ライセンスの MS-DOS ソースをもとにした非公式版です。
Microsoft および NEC のサポート対象外です。LICENSE.TXT、DOS4LIC.TXT を参照。

主な機能
  日本語表示と ROM JFP を使った日本語入力
  2HD フロッピー、2TD (VA2/VA3)、SASI ハードディスク用ドライバー
  2TD からの起動 (2TD があると SASI のドライブ名は 2TD の後になります)
  FORMAT / SYS、PC-Engine にも対応した HDD 起動メニュー
  PRN / AUX、通信速度の設定 (SPEED)、ディスク複製 (DISKCOPY)
  EDIT ファイル名  PC-Engine の ROM エディタ (F10 で保存終了)
  KEDIT ファイル名  従来の EDIT (Ctrl-S で保存、Ctrl-Q で終了、F1 でヘルプ)
  GWBASIC [ファイル名]  GW-BASIC (英数字テキスト版、GWLIC.TXT 参照)
  F2 で RUN、SYSTEM で DOS に戻ります。グラフィックと音声は非対応です。
  VZ ファイル名  VZ Editor 1.60 (VZVA4.DOC、VZLIC.TXT 参照)
  F1 でメニュー、Esc S と Return で保存、Esc Q と Y で終了。
  NG ファイル名  Shift-JIS 対応エディタ Ng (ライセンスは NGLIC.TXT)
  Ctrl-X Ctrl-S で保存、Ctrl-X Ctrl-C で終了。JFP FEP は起動時に実行済み。
  VI ファイル名  Shift-JIS 対応 JSTEVIE 1.3 (VILIC.TXT 参照)
  i で挿入、Esc の後に ZZ で保存終了。JFP FEP は起動時に実行済み。
  LESS ファイル名  Shift-JIS 対応ページャー (LESSLIC.TXT 参照)
  Space で次ページ、b で前ページ、/ で検索、q で終了。
  BASIC     本体の N88-日本語 BASIC V3 を起動 (試験版、BIOSAREA=1340)
  VA2 の 8087 使用時は BASIC /87。SYSTEM で DOS に戻ります。
  グラフィックは 640x400 16 色の PSET のみ対応。CLS 3 で文字と画像を消去。
  VA98 /?  PC-98 用アプリケーションの一部を実行する互換ツール
  MOVE でファイルの移動とディレクトリの改名 (使い方は MOVE /?)
  MEM /C でモジュール別の通常メモリ使用量を表示 (使い方は MEM /?)
  DELTREE でディレクトリとその内容を削除 (使い方は DELTREE /?)
  vaeg 専用のホストフォルダー接続: HOSTDRV.TXT を参照。

CONFIG.SYS の BIOSAREA= (16 進セグメント、既定値 1340)
  指定値より下を ROM に残し、1340:0 手前までを DOS に使用。
  DOS はこの領域の先頭からディスクバッファを割り当て、
  空きがあればファイルなどの管理表 (SFT、FCBS、CDS) を置きます。
  ROM がそこに書き込むと、バッファや管理表が上書きされ、
  ファイルが破損することがあります。
  ROM フック・初期値: 10400h-111E3h (INT 94h は 10408h に書込)
  VA2 のプリンタ拡張 (INT 98h): 112B4h-113E1h
  拡張グラフィック (INT 87h): 11400h-130ABh 付近
  1120 はフック・初期値を残しますが、VA2 のプリンタ拡張用の
  領域は DOS が使用します。1140 は両方を残し、グラフィック用の
  領域を DOS に渡します。1000 は全域を DOS に渡します。
  これらの ROM 機能をすべて使う場合は既定値 1340 のままにします。

ソース: https://github.com/FreeDOS-88VA/MS-DOS
ブランチ: main (ビルドは make)

VAEG エミュレーターで動作を確認しました。
実機での動作報告はリリースノートを参照してください。
