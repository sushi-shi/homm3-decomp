# 英雄无敌 III：死亡阴影 3.1 简体中文版
<!-- lang:zh-CN -->

本分支还原 2000 年 7 月发行的简体中文版 `Heroes3.exe`。我们用原版编译器编译还原的 C++ 源码，先逐个核对函数，再比较整个可执行文件。项目仍在进行中，仓库不含游戏本体、素材或可直接运行的中文版。

## 还原进度

<!-- od-match-score:start -->

- 当前完全匹配 **10,759 / 12,844** 个函数，总数包含尚未配对的函数和已确认的版本差异。
- 其中 **3,249** 个函数在中文版和英文完整版中都完全匹配，有 364 个函数仅靠排列顺序区分。
- 完整可执行文件仍待逐字节验证。

<!-- od-match-score:end -->

函数比对时会屏蔽重定位字段并检查已识别的调用目标。两个函数即使机器码相同，也可能只能根据它们在文件中的先后顺序判断各自的身份。详见[函数记录](config/od_baseline.tsv)和[比对方法](docs/reference/od-structure.md)。

## 目录和版本

- [游戏代码](src/Game)和[资源管理](src/ResourceManager)包含主要实现。[VC6 工作区](src/Game/Heroes3.dsw)只保留游戏项目，工程配置仍以英文完整版为参考。
- [原始目录中的地图生成代码](src/Editor)由游戏直接调用。这里保留了原有的路径，便于追踪编译时的文件名和同一份源码的历史。
- [版本差异](docs/versions/sod-3.1-chs.md)记录了中文换行、输入框行数限制和元素城圣杯授予魔法等行为。能在两个版本中共用的函数保持相同的 C++ 实现。
- 源码中的 `OD_ADDRESS(地址, 长度)` 指向中文版函数体，`VA` 指向英文完整版。地址使用虚拟地址，长度单位为字节。没有可靠证据时，保留空缺。

## 在 Linux 下比对函数

准备支持 Flakes 的 Nix 环境、VC6 SP3 工具链和自己持有的简体中文版。工具链的根目录应包含 `msvc/`。把下列路径换成本机路径，`HOMM3_OD_BUILD_DIR` 指向存放 `Heroes3.exe` 的目录。

```sh
export HOMM3_TOOLCHAIN=/path/to/homm3-toolchain-vc6-sp3
export HOMM3_OD_BUILD_DIR=/path/to/sod-chs-2000
nix develop .#build
homm3 odbuild score textntry
```

该命令用 VC6 的 `/Od /ZI` 参数编译文本输入模块，并与中文版对应的函数比对。配对会参考已有的其他模块，单个模块的结果可能与完整记录有差异。比较中文版与英文版的命令还需要另行提供英文版。默认的 `homm3 build` 仍使用英文完整版的配置。

| 文件 | 字节数 | SHA-256 |
| --- | ---: | --- |
| `Heroes3.exe` | 4,521,984 | `7f6d7ba781e51fb7f9121388f351588b15ebc8d0a3febcc44144d151ccebe207` |

## Branches

[英文完整版 4.0](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0)保留地图编辑器、战役编辑器和独立的 Rust 工具。共用的游戏代码和分析工具会同步到本分支。

## 许可与致谢

本项目编写的源码和工具采用 [CC0 1.0](LICENSE)。第三方文件沿用各自的许可。游戏程序、游戏资源和编译器不在许可范围内。感谢 [NH3API](https://github.com/void2012/NH3API) 提供游戏数据结构和命名参考。
