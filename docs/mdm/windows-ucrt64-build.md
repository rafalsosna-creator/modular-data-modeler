# Kompilacja pgModelera 2.0.1 na Windows w MSYS2 UCRT64

Instrukcja dotyczy pgModeler Community z gałęzi `modular-data-modeling`. Build bazowy sprawdzono 10 grudnia 2026 na commicie `a51c26441046cb81bced032d9d388d59b3b22939`, którego kod jest zgodny z upstream `v2.0.1` (`dc4ffb15ddbcbb7825926eed82b11931eafb39a9`). Ta wersja używa CMake i wymaga C++17 oraz Qt co najmniej 6.6. Procedura używa Clanga, Ninja i pakietów UCRT64.

## 1. Przygotowanie środowiska

Sklonuj repozytorium i przejdź na właściwą gałąź, np. przy użyciu Git for Windows. Polecenia od kroku instalacji pakietów wykonuj w terminalu **MSYS2 UCRT64** (`ucrt64.exe`). Z katalogu źródłowego uruchom polecenia w tej samej sesji Bash.

```bash
git clone --branch modular-data-modeling https://github.com/rafalsosna-creator/modular-data-modeler.git
cd modular-data-modeler
git branch --show-current
git rev-parse HEAD
```

Na świeżej instalacji zaktualizuj MSYS2 poleceniem `pacman -Syu`. Jeśli pacman poprosi o zamknięcie terminali podczas aktualizacji, uruchom ponownie UCRT64 i powtórz `pacman -Syu` do końca aktualizacji. W środowisku już przygotowanym zanotuj wersje faktycznie wybranych pakietów.

```bash
if [[ "$MSYSTEM" != UCRT64 || "$MINGW_PREFIX" != /ucrt64 ]]; then
  printf 'Uruchom terminal MSYS2 UCRT64.\n' >&2
  exit 1
fi
pacman -S --needed "${MINGW_PACKAGE_PREFIX}"-{clang,gcc,binutils,cmake,ninja,pkgconf,qt6-base,qt6-svg,qt6-tools,postgresql,libxml2}
```

Przejdź do katalogu checkoutu. Przykładowa ścieżka powłoki dla dysku `C:` to `/c/Users/.../modular-data-modeler`. Używaj krótkiej ścieżki bez spacji dla builda i instalacji. Sprawdź, czy kompilator i narzędzia są dostępne z `/ucrt64/bin`, a konfiguracja używa nagłówków i bibliotek z tego samego prefiksu.

```bash
command -v clang++ cmake ninja windres objdump windeployqt
clang++ -dumpmachine
test -f BuildConfs.cmake
test -f "$MINGW_PREFIX/include/libpq-fe.h"
test -f "$MINGW_PREFIX/include/libxml2/libxml/parser.h"
```

| Składnik | Wersja użyta w próbie |
| --- | --- |
| Windows x64, MSYS2 | Windows build `26300`, `msys2-runtime 3.6.12-1`, `pacman 6.1.0-33` |
| Clang, GCC, binutils | `23.1.7-1`, `16.2.0-7`, `2.47-5` |
| CMake, Ninja, pkgconf | `4.5.1-2`, `1.13.2-1`, `1~3.0.11-2` |
| Qt6 base, SVG, tools | `6.12.1-2`, `6.12.1-1`, `6.12.1-1` |
| PostgreSQL/libpq, libxml2 | `19.0-1`, `2.15.4-3` |

GCC zapewnia standardową bibliotekę C++ dla użytego Clanga w UCRT64. `binutils` dostarcza `windres` i `objdump`. `qt6-tools` dostarcza narzędzia do kompilacji tłumaczeń. Lokalny serwer PostgreSQL nie jest potrzebny do kompilacji ani do eksportu pliku DBM do SQL.

## 2. Konfiguracja, kompilacja i instalacja

Modular Data Modeler korzysta z libpg_query 18.1.0 do rozpoznawania kolumn w `CHECK` i `EXCLUDE`. CMake pobiera przypięte źródła, sprawdza ich SHA‑256 i kompiluje parser statycznie. W kompilacji bez sieci rozpakuj wcześniej to samo archiwum źródłowe i dodaj `-DFETCHCONTENT_SOURCE_DIR_MDM_PG_QUERY=C:/sciezka/libpg_query-18.1.0`. Instalacja zawiera licencje parsera i jego zależności w `third-party/libpg_query`. [Źródła libpg_query 18.1.0](https://github.com/pganalyze/libpg_query/releases/tag/18.1.0)

W `BuildConfs.cmake` upstream wpisuje `C:/msys64/mingw64/bin/clang` i `clang++` już po `project(...)`. Podanie `-DCMAKE_C_COMPILER` i `-DCMAKE_CXX_COMPILER` bez obejścia wystarcza do wykrycia kompilatora przez CMake, natomiast komendy generowane dla Ninja nadal czerpią z wpisów MINGW64. Próba `utils` zakończyła się błędem `CreateProcess failed: The system cannot find the file specified.`. W środowisku z obydwoma toolchainami sprawdź efektywną ścieżkę również wtedy, gdy konfiguracja przechodzi.

Skopiuj wyłącznie moduł konfiguracji CMake do katalogu tymczasowego. Usuń z kopii dwie linie przypisujące ścieżki MINGW64. Przekazany katalog ma pierwszeństwo, ponieważ główny `CMakeLists.txt` dopisuje własną ścieżkę do `CMAKE_MODULE_PATH`. Oryginalny plik i aplikacja mogą być wtedy kompilowane z czystego checkoutu. Gdy upstream później usunie przypisania, sprawdź, czy obejście nadal ma zastosowanie.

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
printf 'Katalog instalacyjny %s\n' "$win/install"
```

Sprawdź w `configure.log`, czy kompilator i import libraries są z `ucrt64`. `--parallel 8` można zmniejszyć w przypadku braku pamięci. Przy zmianie kompilatora użyj nowego katalogu builda. Instalacja zawiera aplikacje `pgmodeler`, `pgmodeler-cli`, `pgmodeler-ch`, `pgmodeler-se`, siedem bibliotek aplikacji i katalogi `schemas`, `conf`, `samples` oraz `lang`. `PGM_PREFIX` jest używany także do zakodowania ścieżek zasobów. `--install --prefix` użyty samodzielnie po konfiguracji nie zmienia tych ustawień.

Przy odtwarzaniu środowiska zachowaj commit, `packages.txt` i log konfiguracji. Repozytorium pakietów MSYS2 jest aktualizowane, więc do odtworzenia konkretnych wersji potrzebna jest ich zachowana kopia wraz z zależnościami. Windowsowy `getbuildnum.bat` wyprowadza numer i datę kompilacji z daty systemowej.

## 3. Biblioteki uruchomieniowe

Do uruchomienia ze standardowego Windows `PATH` rozmieść Qt i jego pluginy za pomocą `windeployqt`, a pozostałe importy PE uzupełnij rekurencyjnie z `ucrt64/bin`. Kopiuj biblioteki tylko z użytego środowiska. Wersjonowane pliki DLL, np. `libxml2-16.dll`, wybieraj przez tablicę importów z faktycznego binarium zamiast stałej listy nazw z poradnika dla MINGW64.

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
        printf 'Brak biblioteki %s wymaganej przez %s\n' "$dll" "$pe" >&2
        exit 1
      fi
      cp "$MINGW_PREFIX/bin/$dll" "$dest/$dll"
      added=1
    done < <(awk '/DLL Name:/ {print $NF}' <<< "$imports")
  done < <(find "$dest" -type f \( -iname '*.dll' -o -iname '*.exe' \) -print0)
  (( added )) || break
done
test -f qtplugins/platforms/qwindows.dll
```

Importy uzupełnione w sprawdzonym środowisku obejmowały `libpq.dll`, `libxml2-16.dll`, `libstdc++-6.dll`, `libgcc_s_seh-1.dll`, `libwinpthread-1.dll`, `libcrypto-4-x64.dll` i `libssl-4-x64.dll`. Skanowanie importów uzupełnia statyczne zależności DLL. Pluginy ładowane dynamicznie wymagają osobnego sprawdzenia danej funkcji. Użyte `--no-translations` pomija tłumaczenia samego Qt podczas wdrożenia. Tłumaczenia pgModelera instaluje wcześniejsze `cmake --install`.

## 4. Próba uruchomienia

Użyj osobnych katalogów na konfigurację próby i pliki tymczasowe. Skopiuj konfigurację instalacji, ponieważ eksport diagramu w CLI oczekuje m.in. `pattern-highlight.conf` w katalogu użytkownika. Następnie wykonaj test bez MSYS2 na ścieżce DLL. Przykład poniżej uruchamia się w PowerShell. Ustaw `$install` na ścieżkę zwróconą przez kompilację.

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
            throw "Eksport $extension nieudany. Sprawdź logi w $run."
        }
    }
    $sql = Get-Content -Raw -LiteralPath (Join-Path $run 'demo.sql')
    [xml]$svg = Get-Content -Raw -LiteralPath (Join-Path $run 'demo.svg')
    if ($sql -notmatch '(?im)^CREATE TABLE\b' -or $sql -notmatch '(?i)FOREIGN KEY' -or
        $svg.DocumentElement.LocalName -ne 'svg') {
        throw "Nieprawidłowy wynik eksportu w $run."
    }
} finally {
    $env:PATH = $oldPath
}
```

Do ręcznej próby GUI uruchom `pgmodeler.exe` z katalogu instalacji i otwórz `samples/demo.dbm`. Sprawdź widoczność tabel i relacji oraz zapis do osobnej kopii i ponowne otwarcie. Dla każdej próby zachowaj oryginalny plik przykładowy.

## 5. Testy Qt

Po każdej zmianie uruchom testy celowane, które pokrywają zmienione zachowanie i zależności objęte zmianą. Pełny zestaw uruchom przed wydaniem lub na żądanie.

Domyślnie uruchamiaj testy automatyczne z `QT_QPA_PLATFORM=offscreen`. Do sprawdzania interakcji z diagramem i trasowania relacji użyj widocznego pulpitu z `QT_QPA_PLATFORM=windows`. Sprawdź między innymi zachowanie linii podczas przeciągania tabeli i zmiany powiększenia. W testach `offscreen` nadal możesz weryfikować geometrię tras i ich odtworzenie po ponownym otwarciu pliku. Każdy tryb uruchom w osobnym procesie QtTest.

Po instalacji Release wróć do tej samej sesji UCRT64 i wykorzystaj jej zmienne. CMake dodaje upstreamowe cele testów w konfiguracji `Debug` z `BUILD_TESTS=ON`. Uruchom odpowiednie binaria QtTest bezpośrednio, z dostępem do bibliotek Debug i zainstalowanych zasobów. Ten zestaw nie potrzebuje bazy PostgreSQL.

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

## 6. Wynik weryfikacji

| Sprawdzenie | Wynik |
| --- | --- |
| Niezmienione skrypty upstream z `-DCMAKE_CXX_COMPILER` UCRT64 | CMake wygenerował build. `utils` zakończył się błędem uruchomienia kompilatora, ponieważ użył `C:/msys64/mingw64/bin/clang++`. |
| Release z konfiguracją UCRT64 | Kompilacja wszystkich celów i instalacja zakończyły się powodzeniem. Pierwszą próbę wykonałem w archiwalnej kopii commitu z dwoma usuniętymi przypisaniami w `BuildConfs.cmake`. Następnie wykonałem pełny build, instalację i wdrożenie od zera poleceniami z tej instrukcji, używając oryginalnego drzewa na gałęzi `modular-data-modeling` i tymczasowego modułu przez `CMAKE_MODULE_PATH`. |
| Wdrożenie i CLI | `pgmodeler-cli --version` zwrócił `2.0.1 20261210.20261210`. Eksport `demo.dbm` do SQL i SVG zakończył się kodem 0 bez MSYS2 w `PATH` po obu kompilacjach. SQL zawiera polecenia `CREATE TABLE` i `FOREIGN KEY` oraz ma identyczną sumę SHA-256 w obu próbach. SVG jest poprawnie parsowalnym dokumentem XML z elementem głównym `svg`. |
| Uruchomienie GUI | Uruchomiony proces z `demo.dbm` i `QT_QPA_PLATFORM=windows` wszedł w stan oczekiwania na zdarzenia. Próba była uruchomiona w ukrytym oknie, więc nie obejmowała sprawdzenia wyświetlonego diagramu. |

| Zestaw QtTest | Zaliczone | Nieudane | Pominięte |
| --- | ---: | ---: | ---: |
| `relationshippersistencetest` | 38 | 3 | 0 |
| `relationshiphistorytest` | 9 | 0 | 1 |
| `relationshiplinestest` | 468 | 0 | 0 |
| `databasemodeltest` | 6 | 0 | 0 |
| `modelwidgettest` | 111 | 0 | 0 |

Ostrzeżenie CMake o `CMP0218` dotyczy upstreamowego ustawienia `CMAKE_WARN_DEPRECATED`. Clang zgłosił także ostrzeżenia o przestarzałych API. Kompilacja i linkowanie w tej konfiguracji zakończyły się poprawnie. Bieżące próby dotyczą standardowej aplikacji i jej modelu przykładowego. Dwukierunkowa zgodność plików po implementacji MDM ma osobne kryteria odbioru w [planie technicznym](technical-plan.md).

W `relationshippersistencetest` trzy asercje wykazały nieaktualne założenie o braku ręcznych przesunięć w plikach przykładowych. `demo.dbm`, `cryptoconcept.dbm` i `northwind.dbm` już w drzewie v2.0.1 zawierają odpowiednio 7, 3 i 5 elementów `<segment>`. Ładowanie i zapis zachowują te elementy na pozostałych relacjach, więc asercja o braku `<segment>` w całym dokumencie nie pozwala ocenić usunięcia pojedynczej relacji. [Próby persystencji](../../tests/src/relationshippersistencetest/relationshippersistencetest.cpp) · [Pliki przykładowe](../../assets/samples).

`relationshiphistorytest` pominął `undoAndRedoOfRelationshipChangesDoNotLeak`, który wymaga kompilacji z LeakSanitizerem.

Dokumentacja zewnętrzna użyta do zestawienia różnic w instrukcji Windows i konfiguracji środowiska. [pgModeler 2.0](https://pgmodeler.io/docs/2.0.0/installation/) · [Środowiska MSYS2](https://www.msys2.org/docs/environments/).

## 7. Sprawdzenie gestu dodawania modułu

W wariancie MDM wybierz **Nowy moduł** na pasku narzędzi. Wpisz `customer` i `cus`, wybierz moduł główny, przeznaczenie biznesowe i typ PK. Kreator pokaże `customer` oraz PK `cus_`. Następnie kliknij na pasku ikonę **Opisowa** (trójkąt obrysowy), przeciągnij od `customer` do pustego obszaru i uzupełnij formularz. Dla nazwy `status`, mnemoniku `sta` oraz przeznaczenia `_d` formularz pokaże tabelę `cus_status_d`, PK `cussta_` i ścieżkę `cus`. Po zatwierdzeniu FK znajduje się w `customer`. Na diagramie Descriptive ma trójkąt obrysowy przy `customer`, z okręgiem przy FK opcjonalnym. Kwadrat oznacza członkostwo modułu.

W środowisku testów z sekcji 5 można uruchomić sam zestaw scenariuszy gestu. Aby sprawdzić także eksport przez niezależną, oryginalną instalację pgModelera 2.0.1, ustaw `MDM_UPSTREAM_CLI` na jej `pgmodeler-cli.exe`.

```bash
export MDM_UPSTREAM_CLI='C:/baseline-pgmodeler/pgmodeler-cli.exe'
QT_QPA_PLATFORM=windows "$work/debug/modelwidgettest.exe" createsRootAndNestedModulesFromToolbar creatingModuleByDraggingMdmRelationship \
  -o "$win/mdm-widget-test.log,txt"
```

Weryfikacja implementacji objęła dziewięć scenariuszy gestu oraz pełny zestaw `modelwidgettest` (120 zaliczeń), `relationshiplinestest` (468), `relationshiphistorytest` (9 i jeden pominięty) i `databasemodeltest` (6). W `relationshippersistencetest` odtworzyły się trzy błędy bazowe opisane w sekcji 6. Wygenerowane pliki `.dbm` dały się odczytać i wyeksportować do SQL oryginalnym CLI pgModelera 2.0.1. Instalacja Release przeszła uruchomienie procesu GUI i próbę CLI bez MSYS2 w `PATH`.

Po dodaniu paska MDM test Qt potwierdził obecność czterech oddzielnych ikon i utworzenie z przycisku kolejno `customer`, `cus_attribute_m` i `cusatr_address`. Test sprawdził podgląd wygenerowanych nazw, pojedynczy PK i undo/redo. Dziewięć scenariuszy gestu relacji przeszło ponownie.
