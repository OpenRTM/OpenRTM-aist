OpenRTM-aist はデュアルライセンスのオープンソースのRTミドルウエアです。  
最新の安定版については、GitHubのReleasesページをご覧ください。

OpenRTM の設定、ビルド、インストールおよび RTコンポーネントの作成を行う前に、  
以下の文書をよくお読みください。

files:  
README      - このファイルの英語版  
README.jp   - このファイル  
COPYRIGHT   - 著作権表示およびライセンスについて  
COPYING.LIB - LGPL (GNU劣等一般公衆利用許諾契約書)  
INSTALL     - インストール手順(英語版)  
INSTALL.jp  - インストール手順  

このプロジェクトは、[コントリビュータ行動規範](.github/CODE_OF_CONDUCT.md)を遵守します。  
受け入れられない振る舞いがあれば n-ando@aist.go.jp まで報告してください。  

# ORB の選択  
OpenRTM-aist は既定で omniORB を使います。CMake のオプション `CORBA` で
ほかの CORBA ORB を選べます：`omniORB`（既定）、`TAO`、`RtORB`、
`ORBexpress`、`rustorb`。例えば [rustorb](https://rustorb.github.io/)
0.9.1 以降では（C++ のパッケージ `rustorb-native-<版>-<プラットフォーム>`
を [Releases](https://github.com/rustorb/rustorb/releases) から、IDL
コンパイラを PyPI から入れて）:

```sh
pip install rustorb-idl
cmake -DCORBA=rustorb -DORB_ROOT=<展開した rustorb-native のディレクトリ> ..
cmake --build .
```

rustorb では C++17 が必要です。

# ドキュメントとIssueトラック  
- [Official Site](http://openrtm.org)
- [Issue Tracking](https://github.com/OpenRTM/OpenRTM-aist/issues)

# 貢献方法  
[the contlibute guideline](https://github.com/OpenRTM/OpenRTM-aist/wiki/How-to-Contribute)をお読みください.

- [バグ報告](https://github.com/OpenRTM/OpenRTM-aist/wiki/How-to-Contribute#バグ報告)
- [機能追加の提案](https://github.com/OpenRTM/OpenRTM-aist/wiki/How-to-Contribute#機能追加の提案)
- [問い合わせ](https://github.com/OpenRTM/OpenRTM-aist/wiki/How-to-Contribute#問い合わせ)
- [Pull Request](https://github.com/OpenRTM/OpenRTM-aist/wiki/How-to-Contribute#pull-request)
