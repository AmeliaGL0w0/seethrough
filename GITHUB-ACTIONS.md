# GitHub Actions: attempt a real Quest build

This is an **unexecuted** workflow intended to overcome an environment without outbound networking, QPM, or Android NDK.

## How to use

1. Create a GitHub repository for these build scripts (can be private).
2. Upload `apply_port.py` and `.github/workflows/compile-quest-1453.yml`, keeping the directory structure.
3. In your GitHub repository, go to **Actions** > **Compile Transparency for Quest 1.45.3** > **Run workflow**.
4. Inspect the run. On success, download the `transparency-quest-1453-unverified` artifact, extract the `.qmod` from it and ONLY test it on Quest Beat Saber 1.45.3. On failure, download `transparency-build-logs` or copy the first relevant error from the Actions run and provide it for further porting.

## What it does

- Clones the official Transparency source at build time.
- Applies the supplied 1.45.3 patch (backs up original files).
- Installs Android NDK r29 through Android SDK Manager and installs QPM CLI v1.5.12 from Rust source.
- Runs `qpm restore`, then `qpm s qmod` using the original PowerShell build scripts.
- Uploads build logs regardless of whether compilation succeeds.

This workflow is **not yet tested**. It may hit dependency, toolchain, source, or API errors that will require editing the patch. Even if it compiles, Meta passthrough functionality is not guaranteed.
