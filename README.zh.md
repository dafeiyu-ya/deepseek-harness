# DeepSeek Harness (Windows ARM64 / 手机 PocketNT 适配版)

[English](README.md) | 中文

> [!NOTE]
> 本仓库（[`dafeiyu-ya/deepseek-harness`](https://github.com/dafeiyu-ya/deepseek-harness)）是基于官方上游仓库 **[deepseek-ai/deepseek-harness](https://github.com/deepseek-ai/deepseek-harness)** 维护的 **Windows ARM64 (`win-arm64`) 个人云端构建与发布分支**，主要用于在 **ARM64 Windows 设备** 以及 **安卓手机通过 [PocketNT](https://github.com/everettjf/PocketNT) 运行的 Windows 11 ARM64 环境** 中开箱即用地安装和运行 DeepSeek Harness 桌面端。
>
> 上游官方仓库：[https://github.com/deepseek-ai/deepseek-harness](https://github.com/deepseek-ai/deepseek-harness)

## Windows ARM64 预构建发布与手机使用说明

- **下载页面**：前往 [GitHub Releases](https://github.com/dafeiyu-ya/deepseek-harness/releases) 获取最新签名产物（由 GitHub Actions `windows-11-arm` 原生构建机自动构建、使用 `dafeiyu` 证书签名并加盖 DigiCert RFC 3161 时间戳）：
  - **手机 PocketNT 推荐**：
    - `deepseek-harness-<version>-win-arm64-setup-arm64.exe`：原生 64 位 ARM64（`0xAA64`）自解压安装器（无 32 位 x86 NSIS 依赖，已内置微软 ARM64 VC++ 运行库）。
    - `deepseek-harness-<version>-win-arm64-portable.zip`：免安装绿色便携版（解压后直接运行 `DeepSeek Harness.exe`）。
  - **常规 Windows 11 ARM64 电脑**：`deepseek-harness-<version>-win-arm64.exe`（标准 NSIS 安装器）。
  - **签名根证书**：`dafeiyu-root-ca.cer`（可选安装到「本地计算机 → 受信任的根证书颁发机构」以通过完整 Authenticode 信任校验）。
- **在手机 PocketNT 上运行的实用提示**：
  - **解除下载拦截**：在 PocketNT 的浏览器里直接下载 `.exe` 会带 `:Zone.Identifier` 标记，可能触发 `smartscreen.exe` 崩溃导致资源管理器卡死；建议优先下载 `portable.zip` 解压运行，或在文件属性中勾选「解除锁定」后再运行安装器。
  - **控制子进程数量**：安卓限制单应用最多 32 个子进程，建议使用以下参数启动以合并 Chromium 服务进程：
    ```bat
    "DeepSeek Harness.exe" --renderer-process-limit=3 --enable-features=NetworkServiceInProcess2 --disable-features=RendererAppContainer,SpareRendererForSitePerProcess,AudioServiceOutOfProcess,StorageServiceOutOfProcess
    ```
  - **正常退出应用**：Windows 版点右上角 `×` 默认最小化到托盘；在 PocketNT 下请通过左上角菜单 **「应用」→「退出」** 彻底退出程序。
  - **开启插件市场「发现」页**：在侧栏 **插件 → 实验性** 下开启 **「自定义插件索引」**，即可在「发现」页添加第三方 `format: 1` 索引源。
- **本分支相对上游的改动**：
  - 桌面端 Windows 签名链路新增云端 PFX 证书模式（保留原有 SafeNet 硬件令牌模式）。
  - 新增 VS 2026 / MSVC 14.52 ARM64 下的 `app-cast` 编译兼容修复。
  - 新增原生 64 位 ARM64 自解压安装程序（[arm64-sfx-installer.cpp](apps/desktop/installer/arm64-sfx-installer.cpp)）与便携版打包流程。
  - 新增 GitHub Actions 云端自动构建与发布工作流（[release-win-arm64.yml](.github/workflows/release-win-arm64.yml)）。

---

## 关于上游 DeepSeek Harness

DeepSeek Harness（`dsh`）是由 [DeepSeek AI](https://deepseek.com) 开发的开源 agent harness（智能体框架）。

它构建于**一切皆插件**的架构之上，由 [Cordis](https://github.com/cordiverse/cordis) 驱动，其设计参见论文 [_A Programming Paradigm for Spatiotemporal Composability_](https://arxiv.org/abs/2608.25512)。

文档：[https://deepseek-harness.github.io/deepseek-harness/](https://deepseek-harness.github.io/deepseek-harness/)

## 开发者预览

DeepSeek Harness 处于 _开发者预览_ 阶段，正在快速迭代。**未来将出现破坏兼容性的变更。**

运行本项目前，请阅读[安全说明](SAFETY.zh.md)。

<a id="run"></a>

## 运行

### 通过 `npm` 运行

安装 `Node.js`，然后运行：

```sh
npx @deepseek-ai/dsh web
```

该命令默认会在 `http://127.0.0.1:3080` 启动 Web UI，本机启动时还会用默认浏览器打开页面。通过 SSH 启动时只打印宿主机 URL，因为本地转发地址由 SSH 客户端或编辑器持有。传入 `--no-open` 可仅运行服务器而不打开浏览器。详见 [Web UI 指南](docs/user/guide/index.zh.md)。

<a id="run-from-source"></a>

### 从源码运行

如需从仓库源码运行：

```sh
git clone https://github.com/deepseek-ai/deepseek-harness.git
cd deepseek-harness
pnpm install
pnpm run build
pnpm dsh web
```

`pnpm run build` 会准备仓库产物。`pnpm dsh web` 会直接使用这些已构建产物，不会重新构建。

## 社区与支持

- 通过 [GitHub Discussions](https://github.com/deepseek-ai/deepseek-harness/discussions) 提交反馈或 bug 报告。
- 为你的插件仓库添加 [`dsh-plugin`](https://github.com/topics/dsh-plugin) 话题，便于被发现。
- 欢迎加入 DeepSeek Harness 企微群！扫描下方二维码填写入群问卷，小助手会定期发送入群邀请。

<table>
  <thead>
    <tr>
      <th align="center">入群问卷</th>
      <th align="center">微信公众号</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td align="center"><a href="https://trtgsjkv6r.feishu.cn/share/base/form/shrcnIt5twSVdLGD52KJBckGCgg"><img src="https://cdn.deepseek.com/harness/readme/community-wecom-survey.png" alt="DeepSeek Harness 入群问卷二维码" width="180" height="180"></a></td>
      <td align="center"><img src="https://cdn.deepseek.com/harness/readme/community-wechat-official-account.png" alt="DeepSeek Harness 团队微信公众号二维码" width="180" height="180"></td>
    </tr>
  </tbody>
</table>

## 参与贡献

参见 [CONTRIBUTING.md](CONTRIBUTING.zh.md)。

## 开发

请先阅读[开发指南](docs/development.zh.md)与[架构文档](docs/architecture.zh.md)。

`pnpm run dev:web` 会在一个终端里完成构建、启动，并在源码修改时重建 client bundle；`make help` 列出 Web 与 Desktop 对应的 Make target。完整表格见开发指南的「应用命令」一节。

面向 agent：请遵循 [AGENTS.md](AGENTS.md)。

## 引用

```bibtex
@misc{deepseek-harness2026,
  title={DeepSeek Harness: Everything is a Plugin},
  author={DeepSeek-AI},
  year={2026},
  publisher={GitHub},
  howpublished={\url{https://github.com/deepseek-ai/deepseek-harness}},
}
```

## 许可证

[MIT](LICENSE)

第三方依赖及其许可证见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。
