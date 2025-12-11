# 编码规范

## About

为了让大家更高效的进行编码协作，让团队中每个人在一致的工具和规范下开发变得非常有必要，所以本文以此出发点介绍推荐的编码环境；

## 编码风格

主要编程语言使用C++11/14完成，默认使用[Google C++ Style](https://google.github.io/styleguide/cppguide.html) 作为代码风格，包括后续的clang-format也是基于此约定；

## VSCode

### 安装

1. 访问[VSCode官网](https://code.visualstudio.com/)下载对应平台的最新版本VSCode安装包进行安装；

2. 将code命令添加到PATH中，以便可以在命令行中快速使用vscode打开目录或编辑文件，参考：[Visual Studio Code](https://code.visualstudio.com/docs/setup/linux)

### 必要的配置项

#### 自动裁剪行尾空格

如下配置，可以在每次保存文件时自动裁剪掉多余的空格；

![image-20201028135208455](./images/trim_trailing_whitespace.png)

###  安装VSCode插件

必要的VSCode插件能显著提升编码效率，例如拼写检查、自动插入修改Header、自动裁剪多余空格、自动按指定的风格格式化代码等；

#### 推荐插件列表

使用方式请参考插件详情链接

[C/C++](https://marketplace.visualstudio.com/items?itemName=ms-vscode.cpptools) :增加了对C/C ++的语言支持，包括IntelliSense和调试等功能。

[Remote-SSH](https://marketplace.visualstudio.com/items?itemName=ms-vscode-remote.remote-ssh) : 使用SSH打开远程计算机上的任何文件夹，并利用VS Code的完整功能集。

[Doxygen Documentation Generator](https://marketplace.visualstudio.com/items?itemName=cschlosser.doxdocgen) : 快捷生成doxygen风格的注释

[CMake](https://marketplace.visualstudio.com/items?itemName=twxs.cmake) : cmake脚本文件语言支持

[compareit](https://marketplace.visualstudio.com/items?itemName=in4margaret.compareit) : 代码比对插件

[korofileheader](https://marketplace.visualstudio.com/items?itemName=OBKoro1.korofileheader) :可以在新建文件时自动插入文件头，并在修改完文件时自动更新文件头中的LasterEditors和LastEditTime字段；

 [配置参考点这里](https://blog.csdn.net/qq_40028324/article/details/82454829) 在vscode的设置里搜索fileheader找到customMade，打开setings.json，参考配置如下（将Author和LastEditors中的名字替换成自己的名字）：

```json
"fileheader.customMade": {
        "Author": "Yinjie Lee",
        "Date": "Do not edit",
        "LastEditors": "Yinjie Lee",
        "LastEditTime": "Do not edit",
    },
```

需保证配置完成后插入的fileheader格式如下：

```c++
/*
 * @Author: Yinjie Lee
 * @Date: 2022-10-22 09:25:59
 * @LastEditors: Yinjie Lee
 * @LastEditTime: 2022-10-28 14:58:38
 */
```

### 配置Clang-Format

#### 安装clang-format

MacOS

```shell
brew install clang-format
```

Ubuntu 18.04

```shell
sudo apt-cache search clang-format
sudo apt-get install clang-format
```

Windows

从[LLVM](https://llvm.org/builds/)单独下载一份最新的clang-format程序：[clang-format-6923b0a7.exe](https://prereleases.llvm.org/win-snapshots/clang-format-6923b0a7.exe)，在windows的C盘创建目录为C:\clang-format\将其复制进去并改名为clang-format.exe

将上诉clang-format所在的目录添加到系统环境变量PATH中，如果能在powershell中执行如下命令行并输出如下，说明配置成功：

```powershell
PS C:> clang-format.exe --version
clang-format version 12.0.0
```

#### 配置VSCode中的Clang_format_path

找到你对应平台上Clang-Format的安装位置，例如在Ubuntu下

```shell
which clang-format
/usr/bin/clang-format
```

打开VSCode的Settings，搜索clang-format，如下，填入上面clang-format执行程序所在的文件目录；

![image-20201027212058371](./images/clang-format-settings.png)

或者在VSCode的Settings.json中加入一行："C_Cpp.clang_format_path": "/usr/local/bin/clang-format",能起到跟上面一样的效果；

在代码所在项目的顶层目录中加入.clang-format文件，作为clang-format的格式化规则文件，每次VSCode保存文件的时候都会自动执行一遍格式化；.clang-format文件可以通过命令行生成一份模板，如下：

```shell
clang-format -style=google -dump-config > .clang-format
```

文件格式参考： [About Clang-Format Style Options](https://clang.llvm.org/docs/ClangFormatStyleOptions.html)

项目的根目录中已经放入了一份.clang-format，基于google风格，只是将行的长度限制改为了120个字符；

## cpplint静态代码检查

因为我们使用的是 google 的编码规范，所以我们直接使用 google 的编码规范检查工具[cpplint](https://github.com/cpplint/cpplint)

安装

```shell
pip install cpplint
```

使用

由于咱们是基于Google的代码风格，并修改了行字符限制等条目，所以得设定一个配置文件让cpplint过滤出一些修改建议，如下CPPLINT.cfg


在根目录运行脚本递归检查整个项目:

```bash
./cpplint.sh
```

若只想检查自己模块的目录，用如下命令:(例如只检查common目录)

```bash
cpplint --quiet --recursive common
```

然后根据输出的建议结果去修改
