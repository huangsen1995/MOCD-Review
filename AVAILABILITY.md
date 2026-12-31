# Release downloads · 下载与校验

## v1.2.0

Download the [Linux archive](https://github.com/huangsen1995/MOCD-Review/releases/download/v1.2.0/MOCD-Linux-x86_64.tar.gz) or [Windows archive](https://github.com/huangsen1995/MOCD-Review/releases/download/v1.2.0/MOCD-Windows-x64.zip) and compare its SHA-256 digest with [SHA256SUMS](https://github.com/huangsen1995/MOCD-Review/releases/download/v1.2.0/SHA256SUMS). The [manual download check](https://github.com/huangsen1995/MOCD-Review/actions/workflows/availability.yml) verifies both packages.

Linux 下可用 `sha256sum MOCD-Linux-x86_64.tar.gz`，Windows 下可用 `Get-FileHash -Algorithm SHA256 .\MOCD-Windows-x64.zip`。将结果与发布页的 SHA256SUMS 对照。

## Previous releases

The [v1.1.0 release](https://github.com/huangsen1995/MOCD-Review/releases/tag/v1.1.0) lists the SHA-256 values for the three downloadable ZIP files. The same values are in [RELEASE_SHA256SUMS](https://github.com/huangsen1995/MOCD-Review/blob/v1.1.0/RELEASE_SHA256SUMS).

```powershell
Get-FileHash -Algorithm SHA256 .\MOCD-*.zip
```

请在下载目录执行上述命令，将输出与发布页中同名文件的 SHA-256 逐项比较。仓库还提供[手动下载检查](https://github.com/huangsen1995/MOCD-Review/actions/workflows/availability.yml)。

The older [MOCD_TXT.zip](https://github.com/huangsen1995/MOCD-Review/releases/download/v1.0.0/MOCD_TXT.zip) remains available from the original tag. Its SHA-256 is `bcd9a7ec378b0c8504d8a1d3b9a2ea66674339d71946f4c617febf9917809f3c`.
