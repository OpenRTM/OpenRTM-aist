<img src="https://user-images.githubusercontent.com/11814060/74723192-84c34200-527d-11ea-835f-1496fb9d0bbb.png" align="right">
<br><br>

## CI Status

| CI Workflow                 | Status                                                                                                                                                     |
|-----------------------------|-------------------------------------------------------------------------------------------------------------------------------------------------------------|
| Windows build               |[![Windows Build](https://github.com/OpenRTM/OpenRTM-aist/actions/workflows/openrtm-windows.yml/badge.svg)](https://github.com/OpenRTM/OpenRTM-aist/actions/workflows/openrtm-windows.yml)|
| Ubuntu build (22.04, 24.04) |[![Ubuntu Build](https://github.com/OpenRTM/OpenRTM-aist/actions/workflows/openrtm-linux.yml/badge.svg)](https://github.com/OpenRTM/OpenRTM-aist/actions/workflows/openrtm-linux.yml)|
| Code analysis               |[![Code Analysis](https://github.com/OpenRTM/OpenRTM-aist/actions/workflows/code-analysis.yml/badge.svg)](https://github.com/OpenRTM/OpenRTM-aist/actions/workflows/code-analysis.yml)|



# OpenRTM-aist

OpenRTM-aist is a dual-license open-source RT-Middleware implementation.

For the latest stable version, please visit the GitHub Releases page.

Carefully read the following files before you configure, build, install  
OpenRTM and develop RT-Components.

files:  
README.md   - This file  
README.jp   - Japanese Version of This file  
COPYRIGHT   - Copyright Notice and License Information  
COPYING.LIB - LGPL Terms and Conditions  
INSTALL     - Installation Instructions  
INSTALL.jp  - Installation Instructions (Japanese)  

This project adheres to the Contributor Covenant [code of conduct](.github/CODE_OF_CONDUCT.md).   
Please report unacceptable behavior to n-ando@aist.go.jp .

# Choosing the ORB
OpenRTM-aist uses omniORB by default. The CMake option `CORBA` chooses
another CORBA ORB: `omniORB` (default), `TAO`, `RtORB`, `ORBexpress` or
`rustorb`. For example, with [rustorb](https://rustorb.github.io/) 0.9.1 or
later (the C++ package `rustorb-native-<version>-<platform>` from its
[releases](https://github.com/rustorb/rustorb/releases), and its IDL
compiler from PyPI):

```sh
pip install rustorb-idl
cmake -DCORBA=rustorb -DORB_ROOT=<the unpacked rustorb-native directory> ..
cmake --build .
```

rustorb needs C++17.

# Resources
- [Official Site](http://openrtm.org)
- [Issue Tracking](https://github.com/OpenRTM/OpenRTM-aist/issues)

# How To Contribute
Please read [the contlibute guideline](https://github.com/OpenRTM/OpenRTM-aist/wiki/How-to-Contribute).

- [Bug Report](https://github.com/OpenRTM/OpenRTM-aist/wiki/How-to-Contribute#バグ報告)
- [Feature Request](https://github.com/OpenRTM/OpenRTM-aist/wiki/How-to-Contribute#機能追加の提案)
- [Inquiry](https://github.com/OpenRTM/OpenRTM-aist/wiki/How-to-Contribute#問い合わせ)
- [Pull Request](https://github.com/OpenRTM/OpenRTM-aist/wiki/How-to-Contribute#pull-request)
