# RadioMic

無線機のように、手元のボタンを押して話すUSBスピーカーマイクです。

ファームウェア：**1.0.0-beta**　PCB：**1.0.0**　外装：**1.0.0-beta**

## 機能

- 内蔵スピーカーで再生
- イヤホンを挿すとイヤホンへ切替え、抜くと内蔵スピーカーへ復帰
- 側面PTTを押している間、マイク音声を入力
- 上部３ボタンで音量・音楽・通話を操作
- USB接続で給電・録音・再生・ボタン操作

STM32F411CEU6とNAU88L24を使用しています。

## ファイル

|場所|内容|
|---|---|
|[firmware/src](firmware/src)|ファームウェア|
|[firmware/include](firmware/include)|設定とヘッダー|
|[firmware/third_party](firmware/third_party)|USBとマイコンの依存ソース|
|[enclosure](enclosure)|FreeCADモデルと印刷用STL|
|[hardware/1.0.0](hardware/1.0.0)|PCB 1.0.0の回路図・基板データ|
|[build.py](build.py)|ビルドツール|

[使い方](docs/USAGE.md) · [ビルド](docs/BUILD.md) · [PCB](docs/hardware.md) · [外装](docs/ENCLOSURE.md) · [ライセンス](docs/licenses.md)

## 動作確認

|接続先|状態|
|---|---|
|PC|音声・上部ボタン・PTT・イヤホン切替を確認|
|Android|音声・ボタン操作を確認。通話終了やアプリ切替後の無音を調整中|
|USB-C iPhone|再生を確認。上部ボタンを調整中|

通話ボタンの操作はOS・アプリによって変わります。
