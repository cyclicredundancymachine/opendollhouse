# Living Sims: verified native Windows playable baseline

Verified 2026-12-02 on Windows 11 x64, English, 1024x768 game canvas.
This records a bounded playable smoke baseline with known test limitations; it
is not an all-tests-green certification or comprehensive expansion/language parity.
No Phase 1 functionality is included.

## Source and licensing

Upstream: https://github.com/zenaror/opendollhouse
Original upstream main: `02ecb8e254001b7c9c7ff3ebd445b17a271b0eb2`, version0.0.1.
Official v0.0.1 tag: `eaa373480eae90cc575cd18b0839caf836bd293e`.
The original source did not compile in this Windows toolchain. This baseline
includes explicit standard headers, one filesystem-path-to-string conversion,
and the Windows mkdir signature correction, plus test-fixture portability fixes.
All upstream licenses, notices and attribution remain intact. Commercial game
assets, tools, builds, profiles and detailed machine logs are excluded from Git.

## Tested environment and dependencies

- Windows 11 Home Single Language x64, version10.0.26300.
- LLVM-MinGW `20261117-ucrt-x86_64`, Clang23.1.6.
- CMake4.5.1, Ninja1.13.2, SDL2 development package2.30.0, zlib1.3.1.
- Steam The Sims Legacy Collection, app3314060, complete installed asset tree.

Official tool archives used:
- https://github.com/mstorsjo/llvm-mingw/releases/download/20261117/llvm-mingw-20261117-ucrt-x86_64.zip
- https://github.com/Kitware/CMake/releases/download/v4.5.1/cmake-4.5.1-windows-x86_64.zip
- https://github.com/ninja-build/ninja/releases/download/v1.13.2/ninja-win.zip
- https://github.com/libsdl-org/SDL/releases/download/release-2.30.0/SDL2-devel-2.30.0-mingw.tar.gz
- https://zlib.net/fossils/zlib-1.3.1.tar.gz

Extract portable tools under `phase0-local/tools` and dependencies under
`phase0-local/deps/sources`, preserving their archive directory names. Place
ninja.exe directly in tools. SDL archive SHA256:
`d44bd8cd869219f43634a898d7735d0c92d4b2cca129f709dc8b98402b36d5f3`.
zlib archive SHA256:
`9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23`.

## Reproduce the build

Run PowerShell from the clone root after extracting the dependencies:

```powershell
$root = (Get-Location).Path
$local = "$root/phase0-local"
$bin = "$local/tools/llvm-mingw-20261117-ucrt-x86_64/bin"
$cmake = "$local/tools/cmake-4.5.1-windows-x86_64/bin/cmake.exe"
$env:PATH = "$bin;$local/tools;$env:PATH"
& $cmake -S "$local/deps/sources/zlib-1.3.1" -B "$local/deps/zlib-build" -G Ninja "-DCMAKE_C_COMPILER=$bin/clang.exe" "-DCMAKE_INSTALL_PREFIX=$local/deps/prefix" -DCMAKE_BUILD_TYPE=Release -DZLIB_BUILD_EXAMPLES=OFF
if ($LASTEXITCODE) { throw 'zlib configuration failed' }
& $cmake --build "$local/deps/zlib-build" --parallel 2
if ($LASTEXITCODE) { throw 'zlib build failed' }
& $cmake --install "$local/deps/zlib-build"
if ($LASTEXITCODE) { throw 'zlib installation failed' }
$prefix = "$local/deps/prefix;$local/deps/sources/SDL2-2.30.0/x86_64-w64-mingw32"
& $cmake -S $root -B "$local/build" -G Ninja "-DCMAKE_CXX_COMPILER=$bin/clang++.exe" "-DCMAKE_PREFIX_PATH=$prefix" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
if ($LASTEXITCODE) { throw 'application configuration failed' }
& $cmake --build "$local/build" --parallel 4
if ($LASTEXITCODE) { throw 'application build failed' }
```

Release application and all75 configured test executables compiled successfully.
Recorded application SHA256:
`EE7C3B0C642D0303965BB062B97CFDCF32AFEE3766936ED3F2FA0DDD4892162C`.
This identifies the tested binary; reproducible instructions do not imply bitwise
identical output on every build machine.

## Launch safely

Copy the entire Steam game installation into `phase0-local/game-data`, without
changing its structure or modifying Steam files/saves. Original verification
matched all10406 copied files by SHA256. Keep writable profiles outside that tree.

```powershell
$env:PATH = "$bin;$local/deps/prefix/bin;$local/deps/sources/SDL2-2.30.0/x86_64-w64-mingw32/bin;$env:PATH"
& "$local/build/engine/platform/desktop/opendollhouse.exe" --data-root "$local/game-data" --save-root "$local/profiles/source-native/saves" --cache-dir "$local/profiles/source-native/cache" --language en-US --skip-intro --width 1024 --height 768
```

On the validation machine this profile contains diagnostic gameplay changes.
Choose another profile name for a clean first-run test. First launch prepares
neighbourhood copies and can be slower than subsequent launches. Administrator
privileges are not needed to play. Save/quit through the game's Options interface.

## Verified flows

- Native startup, neighbourhood map and Goth household with three family members.
- Autonomous movement, time advancement and ordinary household notifications.
- Camera rotation, right-arrow pan and zoom out/in using interface buttons.
- Buy a68-unit Red Canvas Director's Chair; balance2542->2474.
- Build one3-unit carpet tile; balance2474->2471.
- Save house/neighbourhood, exit process, relaunch and reopen house5: chair, floor
  tile, three family portraits and balance2471 restored. House-file hash unchanged
  after reload without resaving. This is an actual Windows UI test with real assets.
- Create a Sim, change clothing/personality, publish a one-member family to the
  bin with20000 funds, then confirm its portrait/family survives process restart.
- Normal menu exit and absence of leftover game or elevated test processes.

These establish compatibility for the tested Steam assets/flows. Long-duration
stability, every expansion interaction, every language and audible output have
not been comprehensively validated. Automated dummy/capture audio checks passed;
that does not prove speaker output.

## Automated checks and retained failures

Run all configured checks, without filtering failures:

```powershell
& "$local/tools/cmake-4.5.1-windows-x86_64/bin/ctest.exe" --test-dir "$local/build" --output-on-failure --parallel 2
```

The full ordinary-user run yielded67 passes and8 failures. Four additional
symlink contracts passed in a separately approved elevated test session after
correcting a fixture path-spelling assertion: lot-rezone-transaction,
neighbourhood-template-reads, desktop-ui-strings-contract and magic-private-profile.
The unchanged-path and outside-directory rejection/sentinel assertions remain.
No game was elevated. Ordinary-user symlink tests may continue to fail when the
Windows account lacks symlink creation privileges. Overall,71 distinct configured
checks have passing evidence across the normal/elevated runs; this is not a
single75-test green run. The ordinary magic-move-in contract was rerun and passed
after its shared fixture changed.

Four failures remain explicitly unresolved:
1. original-needs-panel: fallback text height13 exceeds a7-pixel cell at320x240.
2. original-settings-contract: control3 artwork assertion fails at320x240.
   The native desktop CLI requires at least800x600. Compact rendering remains a
   known defect; its assertions were not removed or silently narrowed.
3. save-import-policy-contract: POSIX permission changes do not inject the intended
   directory-listing error on this Windows filesystem. That fault case is unproven.
4. console-device-paths: the handheld fixture creates a directory component ux0:,
   which Windows rejects. Physical emulated-mount checks are unproven on this host.

This tag preserves the verified playable Windows configuration with these known
limitations. It does not certify the four failing contracts or authorize Phase1.