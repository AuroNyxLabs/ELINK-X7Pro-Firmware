# elink-x7 — ELINK 认知增强系统的 X7 Pro 设备端客户端（FreeInk ELF 应用）

这是 **ELINK 项目自有代码**，不是 BoBoOS 厂商代码。
ELINK 的源码正本在 ELINK 仓库的 `x7/` 目录；本目录里 `src/x7_*.c` 与 `src/x7_*.h`
是构建时从正本同步过来的副本（由 `ELINK/tools/x7_build.sh` 的 stage 步骤生成），
**不要在这里手改**。

| 文件 | 归属 | 说明 |
| --- | --- | --- |
| `app.json` | ELINK | 应用清单：id `elink-x7`，ELF 应用，api 1 |
| `src/elink_main.c` | ELINK | 应用入口 `main()`（构建时 `-Dmain=app_main`），boot -> 渲染主页 -> 刷屏 |
| `src/elink_newlib_errno.c` | ELINK | newlib 的 `__errno` 槽位：应用链了 newlib 的 libm，宿主 ABI 不导出 errno |
| `src/x7_*.c` `src/x7_*.h` | ELINK（同步副本） | ELINK 仓库 `x7/src` 与 `x7/include` 的副本 |

## 构建

```bash
# 在 BoBo-Firmware 仓库根目录
export SIFLI_SDK_TOOLS_PATH=<toolchains>/sifli-tools
python3 app-sdk/build.py app-elink --target sf57 --out <out>
```

产物：`<out>/sf57/elink-x7/app.elf`（stripped）与 `<out>/build/sf57/app.debug.elf`（带符号）。
构建完会跑 `app-sdk/tools/elfcheck.py`（设备加载器同款检查）。

## 已知边界（不要当成已验证）

- 没有真机运行过：墨水屏、麦克风、TLS 全部未验证。
- 宿主 ABI 不导出任何数学函数（`bobo_app.h:510-513`），所以应用自带 newlib 的 libm
  （`-lm`，见 `app-sdk/build.py` 的 `port/macos-arm64` 分支）。
- `.bss` 约 317 KiB（`x7_app_t` 317 KB，其中 `x7_study_pack_t` 231 KB），
  加载器要在设备上分配这么大一块。
- 应用商店还没有 sf32lb57 主板位：`pkgcheck.py` 只检查 ELF 文件头并给出
  `elf_arch_reserved` 警告，**不会下发给设备**。X7 的安装路径是 SD 卡 app 目录。
