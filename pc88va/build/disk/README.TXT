PC-88VA 用 日本語 MS-DOS 4.00 プレビュー

MIT ライセンスの MS-DOS ソースをもとにした非公式版です。
Microsoft および NEC のサポート対象外です。LICENSE.TXT を参照。

主な機能
  日本語表示と ROM JFP を使った日本語入力
  2HD フロッピー、2TD (VA2/VA3)、SASI ハードディスク用ドライバー
  2TD からの起動 (2TD があると SASI のドライブ名は 2TD の後になります)
  FORMAT / SYS、PC-Engine にも対応した HDD 起動メニュー
  PRN / AUX、通信速度の設定 (SPEED)、ディスク複製 (DISKCOPY)
  vaeg 専用のホストフォルダー接続: HOSTDRV.TXT を参照。

CONFIG.SYS の BIOSAREA= (16 進セグメント、既定値 1340)
  指定値より下を ROM に残し、1340:0 手前までを DOS に使用。
  1000 は全域を DOS に使用 (一部の ROM 機能は動作しません)。
  ROM フック・初期値: 10400h-111E3h
  拡張グラフィック BIOS の作業領域: 11400h-130ABh 付近

ソース: https://github.com/FreeDOS-88VA/MS-DOS
ブランチ: release/msdos-va (ビルドは make)

VAEG エミュレーターで動作を確認しました。
実機での動作報告はリリースノートを参照してください。
