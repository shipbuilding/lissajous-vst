# LISSAJOUS（VST3 / AU / スタンドアロン）ベータ版

![LISSAJOUS](docs/dark.png)

2つのオシレーターAとBが互いを変調し、その様子を画面が図形で描くシンセサイザーです。[FM-1版のLISSAJOUS](https://github.com/shipbuilding/lissajous-fm1)をもとに、音の計算を高い精度で作り直しました。

Buchlaのコンプレックスオシレーターにインスパイアされています。特定の楽器の複製や再現ではなく、Buchlaとは関係ありません。制作：**oasi instruments**。[English](README.md)

**これはベータ版（0.4.1）です。** 保存した音色やプロジェクトは、今後の版で同じように開けないことがあります。制作者が試しているのはApple SiliconのMac 1台だけです。Windows、Linux、Intel Mac用は、自動のビルドと検査だけをしています。不具合はIssuesで知らせてください。

## 入れ方

[Releases](https://github.com/shipbuilding/lissajous-vst/releases)から、お使いのシステム用のファイルをダウンロードします。

| | VST3 | AU |
|---|---|---|
| macOS 11以降 | `~/Library/Audio/Plug-Ins/VST3` | `~/Library/Audio/Plug-Ins/Components` |
| Windows 10以降（64ビット） | `C:\Program Files\Common Files\VST3` | |
| Linux（64ビット） | `~/.vst3` | |

置いたら、DAWでプラグインを再スキャンしてください。スタンドアロンのアプリは、そのまま開けます。

有料の証明書による署名はしていません。macOSでは最初に開くときに止められるので、「システム設定」の「プライバシーとセキュリティ」で許可するか、自分でビルドしてください。WindowsでもSmartScreenの警告が出ることがあります。

## 使い方

- ノブは上下にドラッグします。Shiftを押しながらで微調整、ダブルクリックで初期値です。FREQは、AとBが単純な比になる所で止まります。
- **つなぐ**：FUNC 1、FUNC 2、SUM、MAX、RANDOM、VELO、WHEEL、AFTERの丸い端子を、ノブかFM、AM、TIMBREのボタンに落とします。深さ50でつながり、PINSにも入ります。途中でタブに重ねると、そのタブが開きます。
- **深さ**：ノブの下の点を上下にドラッグすると変わり、ダブルクリックで外れます。目盛りの外側に、届く範囲といまの効き目が出ます。
- **画面**：中央の下で、図形（SCOPE）と音色全体の図（HOME）を選びます。DARKとLIGHTは右上です。
- **SEQ**：ステップを上下にドラッグして音程、ダブルクリックで休符。RECを押すと、弾いた音が順に入ります。
- **MIDI**：ピッチベンド ±2、CC1 WHEEL、プレッシャー AFTER、CC74 BのTIMBRE、CC71 A>B。

色は、何が動かしているかを表します。青はA、橙はB、緑はFUNC、黄はRANDOMです。

ビルドの方法とライセンスは[README.md](README.md)にあります。コードはGPL-3.0-only、JUCEを含むビルド済みのプラグインはAGPLv3です。
