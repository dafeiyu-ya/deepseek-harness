# DeepSeek Harness (Windows ARM64 / PocketNT Edition)

English | [中文](README.zh.md)

> [!NOTE]
> This repository ([`dafeiyu-ya/deepseek-harness`](https://github.com/dafeiyu-ya/deepseek-harness)) is a **Windows ARM64 (`win-arm64`) cloud-build and release fork** of the official upstream project **[deepseek-ai/deepseek-harness](https://github.com/deepseek-ai/deepseek-harness)**, tailored for running DeepSeek Harness Desktop natively on **Windows on ARM** devices and **Android phones running Windows 11 ARM64 via [PocketNT](https://github.com/everettjf/PocketNT)**.
>
> Upstream repository: [https://github.com/deepseek-ai/deepseek-harness](https://github.com/deepseek-ai/deepseek-harness)

## Windows ARM64 Releases & Running on Phone (PocketNT)

- **Downloads**: Grab the latest signed ARM64 builds from [GitHub Releases](https://github.com/dafeiyu-ya/deepseek-harness/releases) (built on GitHub-hosted `windows-11-arm` runners, Authenticode-signed with PFX + DigiCert RFC 3161 SHA-256 timestamp):
  - **Recommended for PocketNT (Android ARM64)**:
    - `deepseek-harness-<version>-win-arm64-setup-arm64.exe`: Native 64-bit ARM64 (`0xAA64`) self-extracting installer (no 32-bit x86 NSIS stub, bundles Microsoft ARM64 VC++ CRT DLLs).
    - `deepseek-harness-<version>-win-arm64-portable.zip`: Portable ZIP (unzip and run `DeepSeek Harness.exe` directly).
  - **Standard Windows 11 ARM64 PCs**: `deepseek-harness-<version>-win-arm64.exe` (standard NSIS installer).
  - **Root CA Certificate**: `dafeiyu-root-ca.cer` (optional; install into `Local Machine -> Trusted Root Certification Authorities` for full Authenticode trust).
- **Tips for PocketNT**:
  - **Unblock downloaded `.exe`**: Files downloaded inside PocketNT's browser receive `:Zone.Identifier` (`ZoneId=3`), which can trigger a `smartscreen.exe` crash in Explorer. Prefer `portable.zip`, or unblock the `.exe` in Properties before running.
  - **Reduce Chromium child processes**: Android enforces a 32-process limit; launch with the same process-reduction flags PocketNT applies to Chrome/Edge:
    ```bat
    "DeepSeek Harness.exe" --renderer-process-limit=3 --enable-features=NetworkServiceInProcess2 --disable-features=RendererAppContainer,SpareRendererForSitePerProcess,AudioServiceOutOfProcess,StorageServiceOutOfProcess
    ```
  - **Clean exit**: Clicking `×` hides to the system tray on Windows; use the top-left menu **Application → Exit** to quit completely.
  - **Plugin Discovery**: Enable **Custom plugin indexes** under **Plugins → Experimental** to add third-party `format: 1` index URLs.
- **Fork additions over upstream**:
  - Cloud PFX code-signing support alongside upstream's SafeNet hardware token signer.
  - MSVC 14.52 / VS 2026 ARM64 compatibility fix for `app-cast`.
  - Native 64-bit ARM64 SFX installer ([arm64-sfx-installer.cpp](apps/desktop/installer/arm64-sfx-installer.cpp)) and portable ZIP packaging.
  - Automated `windows-11-arm` cloud build and GitHub Release workflow ([release-win-arm64.yml](.github/workflows/release-win-arm64.yml)).

---

## About Upstream DeepSeek Harness

DeepSeek Harness (`dsh`) is an open-source agent harness developed by [DeepSeek AI](https://deepseek.com).

It is built on an **everything-is-a-plugin** architecture and powered by [Cordis](https://github.com/cordiverse/cordis), whose design is described in [_A Programming Paradigm for Spatiotemporal Composability_](https://arxiv.org/abs/2608.25512).

Documentation: [https://deepseek-harness.github.io/deepseek-harness/](https://deepseek-harness.github.io/deepseek-harness/)

## Developer preview

DeepSeek Harness is in _developer preview_ and iterating rapidly. **THERE WILL BE COMPATIBILITY-BREAKING CHANGES.**

Review the [safety notice](SAFETY.md) before running the project.

## Run

### Run from `npm`

Install `Node.js`, then run:

```sh
npx @deepseek-ai/dsh web
```

The command starts the Web UI at `http://127.0.0.1:3080` by default and opens it in the default browser for a local launch. An SSH launch only prints the host URL because the SSH client or editor owns the local forwarded address. Pass `--no-open` to run the server without opening a browser. See [Web UI guide](docs/user/guide/index.md).

### Run from source

To run from a repository checkout:

```sh
git clone https://github.com/deepseek-ai/deepseek-harness.git
cd deepseek-harness
pnpm install
pnpm run build
pnpm dsh web
```

`pnpm run build` prepares the repository artifacts. `pnpm dsh web` uses those built artifacts without rebuilding.

## Community and support

- Submit feedback or bug reports through [GitHub Discussions](https://github.com/deepseek-ai/deepseek-harness/discussions).
- Add the [`dsh-plugin`](https://github.com/topics/dsh-plugin) topic to your plugin repository for discoverability.
- Join <a href="https://discord.gg/4MrtZUhpxg">DeepSeek Harness Discord community</a>.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md).

## Development

Start with the [development guide](docs/development.md) and [architecture documentation](docs/architecture.md).

`pnpm run dev:web` builds, serves, and rebuilds client bundles on source edits in one terminal, and `make help` lists the matching Make targets for Web and Desktop; the guide's application commands section owns the full table.

For agents, follow [AGENTS.md](AGENTS.md).

## Citation

```bibtex
@misc{deepseek-harness2026,
  title={DeepSeek Harness: Everything is a Plugin},
  author={DeepSeek-AI},
  year={2026},
  publisher={GitHub},
  howpublished={\url{https://github.com/deepseek-ai/deepseek-harness}},
}
```

## License

[MIT](LICENSE)

Third-party dependencies and their licenses are disclosed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
