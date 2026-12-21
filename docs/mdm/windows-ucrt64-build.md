# Building pgModeler 2.0.1 on Windows with MSYS2 UCRT64

This guide covers pgModeler Community on the `modular-data-modeling` branch. The baseline build was verified on December 10, 2026 at commit `a51c26441046cb81bced032d9d388d59b3b22939`, whose source matches upstream `v2.0.1` (`dc4ffb15ddbcbb7825926eed82b11931eafb39a9`). This version uses CMake and requires C++17 and Qt 6.6 or later. The procedure uses Clang, Ninja and UCRT64 packages.

## 1. Prepare the environment

Clone the repository and switch to the correct branch, for example using Git for Windows. Starting with package installation, run the commands in the **MSYS2 UCRT64** terminal (`ucrt64.exe`). Run the commands from the source directory in the same Bash session.

```bash
git clone --branch modular-data-modeling https://github.com/rafalsosna-creator/modular-data-modeler.git
cd modular-data-modeler
git branch --show-current
git rev-parse HEAD
```

On a fresh installation, update MSYS2 with `pacman -Syu`. If pacman asks you to close the terminal during the update, restart UCRT64 and repeat `pacman -Syu` until the update completes. In an existing environment, record the versions of the selected packages.

```bash
if [[ "$MSYSTEM" != UCRT64 || "$MINGW_PREFIX" != /ucrt64 ]]; then
  printf 'Start the MSYS2 UCRT64 terminal.\n' >&2
  exit 1
fi
pacman -S --needed "${MINGW_PACKAGE_PREFIX}"-{clang,gcc,binutils,cmake,ninja,pkgconf,qt6-base,qt6-svg,qt6-tools,postgresql,libxml2}
```

Change to the checkout directory. An example shell path for drive `C:` is `/c/Users/.../modular-data-modeler`. Use short paths without spaces for the build and installation. Check that the compiler and tools are available from `/ucrt64/bin` and that the configuration uses headers and libraries from the same prefix.

```bash
command -v clang++ cmake ninja windres objdump windeployqt
clang++ -dumpmachine
test -f BuildConfs.cmake
test -f "$MINGW_PREFIX/include/libpq-fe.h"
test -f "$MINGW_PREFIX/include/libxml2/libxml/parser.h"
```

| Component | Version used for verification |
| --- | --- |
| Windows x64, MSYS2 | Windows build `26300`, `msys2-runtime 3.6.12-1`, `pacman 6.1.0-33` |
| Clang, GCC, binutils | `23.1.7-1`, `16.2.0-7`, `2.47-5` |
| CMake, Ninja, pkgconf | `4.5.1-2`, `1.13.2-1`, `1~3.0.11-2` |
| Qt6 base, SVG, tools | `6.12.1-2`, `6.12.1-1`, `6.12.1-1` |
| PostgreSQL/libpq, libxml2 | `19.0-1`, `2.15.4-3` |

GCC provides the C++ standard library for Clang in UCRT64. `binutils` provides `windres` and `objdump`. `qt6-tools` provides the translation compilation tools. Building the application or exporting a DBM file to SQL requires no local PostgreSQL server.

## 2. Configure, build and install

Modular Data Modeler uses libpg_query 18.1.0 to identify columns referenced in `CHECK` and `EXCLUDE` constraints. CMake downloads the pinned source, verifies its SHA-256 checksum and builds the parser as a static library. For an offline build, extract the same source archive in advance and add `-DFETCHCONTENT_SOURCE_DIR_MDM_PG_QUERY=C:/path/libpg_query-18.1.0`. The installation includes the licenses for the parser and its dependencies in `third-party/libpg_query`. [libpg_query 18.1.0 source](https://github.com/pganalyze/libpg_query/releases/tag/18.1.0)

In upstream `BuildConfs.cmake`, assignments to `C:/msys64/mingw64/bin/clang` and `clang++` occur after `project(...)`. Setting `-DCMAKE_C_COMPILER` and `-DCMAKE_CXX_COMPILER` is enough for CMake to detect the compiler. Without the workaround, the generated Ninja commands still use the MINGW64 paths. The `utils` build failed with `CreateProcess failed: The system cannot find the file specified.`. In an environment with both toolchains, check the actual compiler path even if configuration succeeds.

Copy only the CMake configuration module to a temporary directory. Remove the two MINGW64 path assignments from the copy. The supplied directory takes precedence because the top-level `CMakeLists.txt` appends its own path to `CMAKE_MODULE_PATH`. This allows the build to use an unmodified source checkout. If upstream later removes the assignments, check whether the workaround still applies.

```bash
set -euo pipefail
src=$(cygpath -m "$PWD")
ucrt=$(cygpath -m "$MINGW_PREFIX")
work=$(mktemp -d "${TMPDIR:-/tmp}/pgmodeler-ucrt64.XXXXXX")
win=$(cygpath -m "$work")
mkdir -p "$work/modules"
sed -E '/^[[:space:]]*set\(CMAKE_(C|CXX)_COMPILER C:\/msys64\/mingw64\/bin\/clang(\+\+)?\)[[:space:]]*$/d' \
  BuildConfs.cmake > "$work/modules/BuildConfs.cmake"

pacman -Q "${MINGW_PACKAGE_PREFIX}"-{clang,gcc,binutils,cmake,ninja,pkgconf,qt6-base,qt6-svg,qt6-tools,postgresql,libxml2} \
  | tee "$work/packages.txt"

flags=(
  -G Ninja
  "-DCMAKE_MODULE_PATH=$win/modules"
  "-DCMAKE_PREFIX_PATH=$ucrt"
  "-DCMAKE_C_COMPILER=$ucrt/bin/clang.exe"
  "-DCMAKE_CXX_COMPILER=$ucrt/bin/clang++.exe"
  "-DCMAKE_RC_COMPILER=$ucrt/bin/windres.exe"
  "-DPostgreSQL_INCLUDE_DIR=$ucrt/include"
  "-DPostgreSQL_LIBRARY=$ucrt/lib/libpq.dll.a"
  "-DLIBXML2_INCLUDE_DIR=$ucrt/include/libxml2"
  "-DLIBXML2_LIBRARY=$ucrt/lib/libxml2.dll.a"
  "-DPGM_PREFIX=$win/install"
)
cmake -S "$src" -B "$win/build" "${flags[@]}" -DCMAKE_BUILD_TYPE=Release 2>&1 \
  | tee "$work/configure.log"
cmake --build "$win/build" --parallel 8 2>&1 | tee "$work/build.log"
cmake --install "$win/build" 2>&1 | tee "$work/install.log"
printf 'Installation directory %s\n' "$win/install"
```

Check `configure.log` to confirm that the compiler and import libraries come from `ucrt64`. Reduce `--parallel 8` if memory is limited. Use a new build directory when changing the compiler. The installation includes `pgmodeler`, `pgmodeler-cli`, `pgmodeler-ch`, `pgmodeler-se`, seven application libraries and the `schemas`, `conf`, `samples` and `lang` directories. `PGM_PREFIX` also embeds resource paths. Using `--install --prefix` alone after configuration leaves those settings in place.

Keep the commit, `packages.txt` and the configuration log to reproduce the environment. The MSYS2 package repository changes over time. Reproducing exact versions requires saved copies of the packages and their dependencies. On Windows, `getbuildnum.bat` derives the build number and date from the system date.

## 3. Runtime libraries

To run from a standard Windows `PATH`, deploy Qt and its plugins with `windeployqt`, then recursively resolve the remaining PE imports from `ucrt64/bin`. Copy libraries only from the build environment. For versioned DLLs such as `libxml2-16.dll`, use the actual binary's import table to select the files.

```bash
dest="$work/install"
dest_win="$win/install"
cd "$dest"
windeployqt --release --no-patchqt --no-compiler-runtime --no-opengl-sw \
  --no-translations --plugindir "$dest_win/qtplugins" pgmodeler.exe libgui.dll \
  2>&1 | tee "$work/windeployqt.log"
printf '[Paths]\nPrefix=.\nPlugins=qtplugins\nLibraries=.\n' > qt.conf

sys32=$(cygpath -u "$WINDIR")/System32
declare -A checked
while :; do
  added=0
  while IFS= read -r -d '' pe; do
    if [[ -v 'checked[$pe]' ]]; then continue; fi
    imports=$(objdump -p "$pe")
    checked["$pe"]=1
    while IFS= read -r dll; do
      [[ -n "$dll" ]] || continue
      case "${dll,,}" in api-ms-win-*|ext-ms-win-*) continue ;; esac
      if [[ -f "$dest/$dll" || -f "$sys32/$dll" ]]; then continue; fi
      if [[ ! -f "$MINGW_PREFIX/bin/$dll" ]]; then
        printf 'Missing library %s required by %s\n' "$dll" "$pe" >&2
        exit 1
      fi
      cp "$MINGW_PREFIX/bin/$dll" "$dest/$dll"
      added=1
    done < <(awk '/^[[:space:]]*DLL Name:/ {print $NF}' <<< "$imports")
  done < <(find "$dest" -type f \( -iname '*.dll' -o -iname '*.exe' \) -print0)
  (( added )) || break
done
test -f "$dest/libstdc++-6.dll"
test -f "$dest/qtplugins/platforms/qwindows.dll"
```

In the verified environment, the additional imports included `libpq.dll`, `libxml2-16.dll`, `libstdc++-6.dll`, `libgcc_s_seh-1.dll`, `libwinpthread-1.dll`, `libcrypto-4-x64.dll` and `libssl-4-x64.dll`. Read the complete DLL basename from each `DLL Name:` entry. File names such as `libstdc++-6.dll` contain literal `+` characters. If porting the scanner, preserve those characters and copy missing libraries from the same UCRT64 toolchain. Import scanning resolves statically linked DLL dependencies. Verify each feature that loads plugins dynamically in a separate check. `--no-translations` skips Qt's own translations during deployment. The preceding `cmake --install` installs the pgModeler translations.

## 4. Smoke test for the tools installation

Run this once against the staged Windows installation before replacing `tools/modular-data-modeler`. Set `$install` to the staging directory and `$expectedVersion` to the intended version. Use the packaged `qwindows.dll` with `QT_QPA_PLATFORM=windows` and remove MSYS2 and external Qt plugins from the DLL and plugin search paths. The deployed package may omit the `offscreen` plugin. Reserve `offscreen` for QtTest runs with the development plugins available.

The smoke test checks the CLI version, starts one Modeler process with an isolated profile, creates a disposable diagram through the live CLI, and inspects it in the same session. Both operations must leave the diagram unsaved. Run the entire check in one PowerShell session. After it passes, replace the tools directory and retain the previous installation as a backup. Keep the smoke logs if a check fails and inspect them before rebuilding.

```powershell
$install = 'C:\Users\rafal\Priv\Projects\ai-apps\tools\.mdm-staging-example'
$expectedVersion = '0.1.0-SNAPSHOT.1'
$run = Join-Path ([IO.Path]::GetTempPath()) "mdm-smoke-$([guid]::NewGuid().ToString('N'))"
$conf = Join-Path $run 'conf'
$tmp = Join-Path $run 'tmp'
$diagram = Join-Path $run 'smoke.changes.dbm'
$cli = Join-Path $install 'pgmodeler-cli.exe'
$editor = $null

foreach ($file in @('libstdc++-6.dll', 'qtplugins\platforms\qwindows.dll')) {
    if (-not (Test-Path -LiteralPath (Join-Path $install $file) -PathType Leaf)) {
        throw "Missing runtime file: $file"
    }
}

New-Item -ItemType Directory -Force $conf, $tmp | Out-Null
Copy-Item -Path (Join-Path $install 'conf\*') -Destination $conf -Recurse -Force

$settings = @{
    PATH = "$env:SystemRoot\System32;$env:SystemRoot"
    QT_QPA_PLATFORM = 'windows'
    QT_PLUGIN_PATH = $null
    QT_QPA_PLATFORM_PLUGIN_PATH = $null
    PGMODELER_CONF_PATH = $conf
    PGMODELER_TMP_PATH = $tmp
    PGMODELER_SCHEMAS_PATH = $null
    PGMODELER_TMPL_CONF_PATH = $null
    PGMODELER_SAMPLES_PATH = $null
    PGMODELER_LANG_PATH = $null
    PGMODELER_PLUGINS_PATH = $null
    PGMODELER_PATH = $null
    PGMODELER_CLI_PATH = $null
}
$previous = @{}

function Invoke-SmokeCli($label, $commandLine) {
    $out = Join-Path $run "$label.out"
    $err = Join-Path $run "$label.err"
    $process = Start-Process -FilePath $cli -WorkingDirectory $install `
        -ArgumentList $commandLine -RedirectStandardOutput $out `
        -RedirectStandardError $err -WindowStyle Hidden -PassThru
    if (-not $process.WaitForExit(35000)) {
        $process.Kill()
        throw "$label timed out. Logs: $run"
    }
    if ($process.ExitCode -ne 0) {
        throw "$label failed with exit code $($process.ExitCode). Logs: $run"
    }
    Get-Content -Raw -LiteralPath $out
}

try {
    foreach ($key in $settings.Keys) {
        $previous[$key] = [Environment]::GetEnvironmentVariable($key, 'Process')
        [Environment]::SetEnvironmentVariable($key, $settings[$key], 'Process')
    }

    $version = Invoke-SmokeCli 'version' '--version'
    if ($version -notmatch ('(?m)^MDM Modeler CLI ' + [regex]::Escape($expectedVersion) + '(?:\s|$)')) {
        throw "Unexpected version: $version"
    }

    $editor = Start-Process -FilePath (Join-Path $install 'pgmodeler.exe') `
        -WorkingDirectory $install -WindowStyle Hidden -PassThru
    $sessions = Join-Path $conf 'mdm-sessions'
    $startup = [Diagnostics.Stopwatch]::StartNew()
    while (-not (Get-ChildItem -LiteralPath $sessions -Filter '*.session' -ErrorAction SilentlyContinue)) {
        if ($editor.HasExited -or $startup.Elapsed.TotalSeconds -ge 20) {
            throw "Modeler did not start its CLI session. Logs: $run"
        }
        Start-Sleep -Milliseconds 150
    }

    $created = Invoke-SmokeCli 'create' ('--mdm diagram.new --diagram "' + $diagram + '"') |
        ConvertFrom-Json
    $inspected = Invoke-SmokeCli 'inspect' ('--mdm diagram.inspect --diagram "' + $diagram + '"') |
        ConvertFrom-Json
    if (-not $created.ok -or -not $inspected.ok -or -not $created.diagram.sessionId -or
        $inspected.diagram.sessionId -ne $created.diagram.sessionId -or
        (Test-Path -LiteralPath $diagram)) {
        throw "The live CLI smoke test failed. Logs: $run"
    }

    "Smoke test passed for $expectedVersion. Logs: $run"
} finally {
    if ($editor -and -not $editor.HasExited) {
        $editor.Kill()
        $null = $editor.WaitForExit(5000)
    }
    foreach ($key in $previous.Keys) {
        [Environment]::SetEnvironmentVariable($key, $previous[$key], 'Process')
    }
}
```

### Optional export and visual checks

Use separate directories for the test configuration and temporary files. Copy the installed configuration because the CLI diagram export expects files such as `pattern-highlight.conf` in the user configuration directory. Then run the test with MSYS2 out of the DLL search path. Run the example in PowerShell and set `$install` to the path reported by the build.

```powershell
$install = 'C:\msys64\tmp\pgmodeler-ucrt64.XXXXXX\install'
$run = Join-Path (Split-Path $install -Parent) 'smoke'
$conf = Join-Path $run 'conf'
$tmp = Join-Path $run 'tmp'
New-Item -ItemType Directory -Force $conf, $tmp | Out-Null
Copy-Item -Path (Join-Path $install 'conf\*') -Destination $conf -Recurse -Force
$env:PGMODELER_CONF_PATH = $conf
$env:PGMODELER_TMP_PATH = $tmp
$env:QT_QPA_PLATFORM = 'windows'
$env:QT_PLUGIN_PATH = $null
$env:QT_QPA_PLATFORM_PLUGIN_PATH = $null
$oldPath = $env:PATH
$sample = Join-Path $install 'samples\demo.dbm'
$cli = Join-Path $install 'pgmodeler-cli.exe'
try {
    $env:PATH = Join-Path $env:SystemRoot 'System32'
    foreach ($format in @('file', 'svg')) {
        $extension = if ($format -eq 'file') { 'sql' } else { 'svg' }
        $output = Join-Path $run "demo.$extension"
        $process = Start-Process -FilePath $cli -WorkingDirectory $install `
            -ArgumentList "--export-to-$format --input `"$sample`" --output `"$output`"" `
            -RedirectStandardOutput (Join-Path $run "$extension.log") `
            -RedirectStandardError (Join-Path $run "$extension.err") `
            -PassThru -Wait -WindowStyle Hidden
        if ($process.ExitCode -ne 0) {
            throw "The $extension export failed. Check the logs in $run."
        }
    }
    $sql = Get-Content -Raw -LiteralPath (Join-Path $run 'demo.sql')
    [xml]$svg = Get-Content -Raw -LiteralPath (Join-Path $run 'demo.svg')
    if ($sql -notmatch '(?im)^CREATE TABLE\b' -or $sql -notmatch '(?i)FOREIGN KEY' -or
        $svg.DocumentElement.LocalName -ne 'svg') {
        throw "Invalid export result in $run."
    }
} finally {
    $env:PATH = $oldPath
}
```

For a manual GUI check, start `pgmodeler.exe` from the installation directory and open `samples/demo.dbm`. Check that the tables and relationships are visible, save a separate copy and reopen it. Keep the original sample file intact for each check.

## 5. Qt tests

After each change, run focused tests covering the changed behavior and affected dependencies. Run the full suite before a release or on request.

Run automated tests with `QT_QPA_PLATFORM=offscreen` by default. To check diagram interactions and relationship routing, use a visible desktop with `QT_QPA_PLATFORM=windows`. Check how lines behave when dragging a table and changing the zoom. Offscreen tests can still verify route geometry and its restoration after reopening the file. Run each mode in a separate QtTest process.

After installing the Release build, return to the same UCRT64 session and reuse its variables. CMake adds upstream test targets when the `Debug` configuration uses `BUILD_TESTS=ON`. Run the relevant QtTest binaries directly with access to the Debug libraries and installed resources. This suite requires no PostgreSQL database.

```bash
cmake -S "$src" -B "$win/debug" "${flags[@]}" -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTS=ON
suites=(relationshippersistencetest relationshiphistorytest relationshiplinestest databasemodeltest modelwidgettest clitest)
cmake --build "$win/debug" --target "${suites[@]}" --parallel 8
mkdir -p "$work/test-conf" "$work/test-tmp"
cp -r "$work/install/conf/." "$work/test-conf/"
(
  export PATH="$work/debug:$PATH"
  export PGMODELER_CONF_PATH="$win/test-conf" PGMODELER_TMP_PATH="$win/test-tmp"
  export PGMODELER_SCHEMAS_PATH="$win/install/schemas"
  export PGMODELER_TMPL_CONF_PATH="$win/install/conf"
  export PGMODELER_SAMPLES_PATH="$win/install/samples"
  export QT_QPA_PLATFORM=offscreen
  status=0
  for suite in "${suites[@]}"; do
    "$work/debug/$suite.exe" -o "$win/$suite.log,txt" || status=1
    grep -m 1 'Totals:' "$work/$suite.log" || status=1
  done
  exit "$status"
)
```

## 6. Verification results

| Check | Result |
| --- | --- |
| Unmodified upstream scripts with the UCRT64 `-DCMAKE_CXX_COMPILER` | CMake generated the build. The `utils` target failed to start the compiler because it used `C:/msys64/mingw64/bin/clang++`. |
| Release build with the UCRT64 configuration | All targets built and installation completed. The first run used an archived copy of the commit with two assignments removed from `BuildConfs.cmake`. A second run rebuilt, installed and deployed from scratch using this guide's commands, the original source tree on `modular-data-modeling` and the temporary module supplied through `CMAKE_MODULE_PATH`. |
| Deployment and CLI | `pgmodeler-cli --version` returned `2.0.1 20261210.20261210`. Exporting `demo.dbm` to SQL and SVG returned exit code 0 without MSYS2 on `PATH` after both builds. The SQL contains `CREATE TABLE` and `FOREIGN KEY` statements and has the same SHA-256 checksum in both runs. The SVG parses as XML and has `svg` as its root element. |
| GUI startup | The process started with `demo.dbm` and `QT_QPA_PLATFORM=windows` and entered its event loop. The check used a hidden window, so it did not verify the displayed diagram. |

| QtTest suite | Passed | Failed | Skipped |
| --- | ---: | ---: | ---: |
| `relationshippersistencetest` | 38 | 3 | 0 |
| `relationshiphistorytest` | 9 | 0 | 1 |
| `relationshiplinestest` | 468 | 0 | 0 |
| `databasemodeltest` | 6 | 0 | 0 |
| `modelwidgettest` | 111 | 0 | 0 |

The CMake warning about `CMP0218` concerns the upstream `CMAKE_WARN_DEPRECATED` setting. Clang also reported deprecated API warnings. Compilation and linking succeeded with this configuration. The baseline checks cover the standard application and its sample model. The [archived technical plan](https://github.com/rafalsosna-creator/modular-data-modeler/blob/management/management/archive/technical-plan.md) defines separate acceptance criteria for two-way file compatibility after implementing MDM.

Three assertions in `relationshippersistencetest` exposed an outdated assumption that the sample files contain no manually offset lines. In the v2.0.1 source tree, `demo.dbm`, `cryptoconcept.dbm` and `northwind.dbm` already contain 7, 3 and 5 `<segment>` elements, respectively. Loading and saving preserve these elements on other relationships, so a document-wide assertion that no `<segment>` exists cannot verify removal of a single relationship. [Persistence tests](../../tests/src/relationshippersistencetest/relationshippersistencetest.cpp) · [Sample files](../../assets/samples).

`relationshiphistorytest` skipped `undoAndRedoOfRelationshipChangesDoNotLeak`, which requires a build with LeakSanitizer.

External documentation used to compare the Windows instructions and environment settings. [pgModeler 2.0](https://pgmodeler.io/docs/2.0.0/installation/) · [MSYS2 environments](https://www.msys2.org/docs/environments/).

## 7. Check the add-module gesture

In the MDM variant, select **New module** on the toolbar. Enter `customer` and `cus`, then select a root module, Business as the module kind and a PK type. The form previews `customer` and the `cus_` PK. Select the **Descriptive** icon on the toolbar (an outlined triangle), drag from `customer` to an empty area and complete the form. For name `status`, mnemonic `sta` and kind `_d`, the form shows table `cus_status_d`, PK `cussta_` and path `cus`. After confirmation, the FK belongs to `customer`. The diagram shows an outlined Descriptive triangle at `customer` and a circle for an optional FK. A square denotes Module membership.

In the test environment from section 5, you can run just the gesture scenarios. To verify export with an independent, unmodified pgModeler 2.0.1 installation, set `MDM_UPSTREAM_CLI` to that installation's `pgmodeler-cli.exe`.

```bash
export MDM_UPSTREAM_CLI='C:/baseline-pgmodeler/pgmodeler-cli.exe'
QT_QPA_PLATFORM=windows "$work/debug/modelwidgettest.exe" createsRootAndNestedModulesFromToolbar creatingModuleByDraggingMdmRelationship \
  -o "$win/mdm-widget-test.log,txt"
```

Implementation verification covered nine gesture scenarios and the full `modelwidgettest` (120 passed), `relationshiplinestest` (468 passed), `relationshiphistorytest` (9 passed and 1 skipped) and `databasemodeltest` (6 passed) suites. The three baseline failures described in section 6 recurred in `relationshippersistencetest`. The original pgModeler 2.0.1 CLI successfully read the generated `.dbm` files and exported them to SQL. The Release installation passed the GUI process startup and CLI smoke tests without MSYS2 on `PATH`.

After the MDM toolbar was added, a Qt test verified that it displayed four separate icons and that the add-module button created `customer`, `cus_attribute_m` and `cusatr_address` in sequence. The test checked generated name previews, a single PK and undo/redo. All nine relationship gesture scenarios passed again.
