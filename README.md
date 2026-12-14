# Drum Sampler (VST3 インストゥルメント)

音声ファイルをパッドにドラッグ＆ドロップして MIDI ノートで鳴らすドラム/リズム用サンプラーです。
Windows 10 + Cubase 15 向け（VST3、64bit）。JUCE 8 で作っています。

## 機能

| 機能 | 内容 |
|---|---|
| パッド | 16 個（初期ノート: C1〜D#2 = MIDI 36〜51、GM ドラム配置と同じ並び） |
| 読み込み | パッドや波形表示にファイルをドラッグ＆ドロップ。複数ファイルを落とすと隣のパッドへ順に入る。`Load...` ボタンでも可 |
| 対応形式 | WAV / AIFF / FLAC / OGG / MP3 |
| ノート割り当て | パッドごとに `Note` で 0〜127 を選択。`MIDI Learn` を押して鍵盤を弾くとそのノートに割り当て（同じノートを複数パッドにするとレイヤー） |
| ピッチシフト | `Pitch` ±24 半音 + `Fine` ±100 セント。<br>`Pitch keeps length` OFF: サンプラー的（高いと短くなる）／ ON: 長さを保ったままピッチだけ変える |
| タイムストレッチ | `Stretch` x0.25〜x4（ピッチを変えずに長さを変える、WSOLA 方式） |
| リバース | `Reverse` で逆再生 |
| EQ | 3 バンド（Low シェルフ / Mid ピーク + Q / High シェルフ、各 ±24 dB） |
| トリミング | 波形表示の白い縦線 2 本（開始・終了）を左右にドラッグして鳴らす範囲を決める。ダブルクリックで元に戻る |
| コンプ | 波形表示の点線（横線）を上下にドラッグ。線より大きい部分（オレンジ色）が潰れる。4:1 固定・自動メイクアップの簡易コンプ。いちばん外側で Off、ダブルクリックで Off |
| ゲート | `Threshold`（Off / -80〜0 dB）より小さくなると音を切るノイズゲート。`Hold` で開いている最短時間、`Release` で閉じる速さ。余韻を短く切ったり、ゲートリバーブ風の音にできる |
| トランジェントシェイパー | `Attack` ±100%: 叩いた瞬間のアタックを強調/弱める。`Sustain` ±100%: 余韻を伸ばす/削る |
| ベロシティ | 強く弾くほど大きく鳴る。`Vel Sens` 100% で 2 乗カーブ、0% でベロシティ無視 |
| その他 | Volume / Pan / Attack / Release / One shot（OFF にするとノートオフで Release）/ Choke グループ（クローズドハイハットでオープンを止める等） |

- パッドをクリックすると試聴できます（クリックする位置が上ほど強いベロシティ）。
- すべてのパラメーターは Cubase からオートメーションできます（`Pad 1 Pitch` など）。
- プロジェクト保存時はパラメーターと**サンプルファイルのパス**が保存されます。ファイルを移動・削除すると `(missing)` と表示されるので、サンプルはプロジェクトフォルダ内などに置いておくのがおすすめです。

## Windows でのビルド方法

### 方法 A: 自分の PC でビルド

1. 以下をインストール
   - [Visual Studio 2022 Community](https://visualstudio.microsoft.com/ja/)（インストーラーで「C++ によるデスクトップ開発」にチェック）
   - [CMake](https://cmake.org/download/)（3.22 以上。インストール時に PATH に追加）
   - [Git](https://git-scm.com/)（JUCE の自動ダウンロードに使用）
2. このフォルダでコマンドプロンプトを開き `build_windows.bat` を実行（初回は JUCE のダウンロードとビルドで数分かかります）
3. できた `build\DrumSampler_artefacts\Release\VST3\Drum Sampler.vst3`（フォルダ）を
   `C:\Program Files\Common Files\VST3\` にコピー（管理者権限が必要）

### 方法 B: GitHub Actions でビルド（Visual Studio 不要）

このフォルダを GitHub リポジトリに push すると `.github/workflows/build-windows.yml` が自動で動き、
Actions の実行結果ページの「Artifacts」から `DrumSampler-VST3-Windows` を zip でダウンロードできます。
中身の `Drum Sampler.vst3` を上と同じ場所にコピーしてください。

## Cubase 15 での使い方

1. Cubase を起動（新しいプラグインは起動時にスキャンされます。出てこなければ「スタジオ > VST プラグインマネージャー」で再スキャン）
2. インストゥルメントトラックを作成 → `MyPlugins > Drum Sampler` を選択
3. プラグイン画面のパッドに WAV などをドラッグ
4. MIDI キーボードや MIDI パートで C1(36) から鳴らす。
   Cubase のドラムエディターで使う場合はドラムマップを作るとパッド名で打ち込めます

※ スタンドアロン版（`Standalone\Drum Sampler.exe`）もできるので、Cubase なしで動作確認できます。

## ファイル構成

```
CMakeLists.txt                  ビルド設定（JUCE が無ければ自動ダウンロード）
build_windows.bat               Windows 用ビルドスクリプト
Source/PluginProcessor.*        音声処理（ボイス、MIDI、EQ、状態保存）
Source/PluginEditor.*           GUI（パッド、波形、ノブ）
Source/SampleDSP.h              リバース、タイムストレッチ(WSOLA)、EQ フィルター
.github/workflows/              GitHub Actions 用 Windows ビルド
```

## 仕組みメモ

- リバース・タイムストレッチ・「長さを保つピッチシフト」は、ノブを動かすとバックグラウンドで加工済みサンプルを作り直して差し替えます（音声スレッドは止まりません）。長いサンプルでは反映に一瞬かかります。
- 1 パッドの音の流れ: サンプル再生（開始〜終了）→ ゲート → トランジェントシェイパー → コンプ → EQ → Volume / Pan。
- ピッチは再生速度で変えます（エルミート補間）。`Pitch keeps length` ON のときは、先にピッチ比のぶんタイムストレッチしてから速度を変えることで長さを保ちます。
- 1 パッドあたり最大 60 秒、全体で同時発音 64 ボイス。
