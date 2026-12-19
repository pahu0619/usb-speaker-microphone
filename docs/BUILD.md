# ビルド

## 準備

- Python 3
- Arm GNU Toolchain 14.2.Rel1（Windows）

依存ソースはfirmware/third_partyに収録しています。

## コンパイル確認

```powershell
python build.py --toolchain C:/Tools/arm-gnu-toolchain/bin --check
```

buildにELFと確認結果を出力します。

## 書込みデータ

自分に割り当てられたVID/PIDを指定してビルドします。

```powershell
python build.py --toolchain C:/Tools/arm-gnu-toolchain/bin --vid YOUR_VID --pid YOUR_PID
```

YOUR_VIDとYOUR_PIDを0xで始まる16進数へ置き換えます。HEXとBINはbuildへ出力します。書込み先アドレスは0x08000000です。

ファームウェアの版は1.0.0-betaです。正式な製品用VID/PIDは申請準備中です。

## 設定

|ファイル|内容|
|---|---|
|firmware/include/board_pins.h|ピン割当|
|firmware/include/app_config.h|マイクゲインと入力安定時間|
|firmware/include/tusb_config.h|USBクラス設定|
|firmware/include/build_profile.h|実装識別子|
