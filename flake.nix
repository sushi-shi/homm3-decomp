{
  description = "Heroes of Might and Magic III Complete for Windows, Linux, the Mac and the browser";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/64c08a7ca051951c8eae34e3e3cb1e202fe36786";

  outputs = { self, nixpkgs }:
    let
      system = "x86_64-linux";
      pkgs = import nixpkgs { inherit system; };

      # The build of docs/porting.md for Linux, with nixpkgs' Clang: the
      # `linux` preset configured, built
      # and tested in build/linux of this checkout. Clang is the compiler of
      # the browser build too, and GCC has no switch for its warning on the
      # game's narrow enum bit-fields. HOMM3_DATA names an installed game
      # for the resource tests; without it they are skipped. Arguments go
      # to the build step, for example -j4.
      linuxTools = [ pkgs.cmake pkgs.ninja pkgs.pkg-config
                     # tools/button_layers.py works on pictures.
                     (pkgs.python3.withPackages (packages: [ packages.numpy ])) ];
      # The game's window, input, sound and movies.
      librariesOf = host: [ host.sdl3 host.ffmpeg-headless ];
      linuxLibraries = librariesOf pkgs;
      # Dear ImGui paints the editors' dialogs (docs/dialogs.md). It is
      # compiled with them from this source. nixpkgs has 1.91.4 here, which
      # does not break the long lines of an edit yet.
      imgui = pkgs.fetchzip {
        url = "https://github.com/ocornut/imgui/archive/refs/tags/v1.93.1.tar.gz";
        hash = "sha256-CuEeHIhNvUYhIEgsRDHHt0e1scO8dcBkoWnP6sL4wdg=";
      };
      # The window's filters that are not ours (src/Platform/CMakeLists.txt).
      # Nothing of them is part of this tree: the build fetches them and
      # compiles them in as text.
      #
      # 2xSaI by Derek Liauw Kie Fa, as VisualBoyAdvance-M 2.1.4 carries it
      # (GPL-2.0-or-later), for the "BSA" filters: its decisions as a shader.
      twoXSaI = pkgs.fetchurl {
        url = "https://raw.githubusercontent.com/visualboyadvance-m/visualboyadvance-m/09fbcbac07148ea32add848722dab34a7eb4f6b5/src/filters/2xSaI.cpp";
        sha256 = "01y0qiak6y787r99cbgq581wqvw23jw0gpv7z9w94bgsghk1vf2y";
      };
      # AMD FidelityFX Super Resolution 1.0.2 (MIT) for the filters FSR and
      # RCAS: its two headers, licence included, with one edit
      # (cmake/fsr1-hd.sed) that gives RCAS the HD edition's limits.
      fsr1File = name: hash: pkgs.fetchurl {
        url = "https://raw.githubusercontent.com/GPUOpen-Effects/FidelityFX-FSR/v1.0.2/ffx-fsr/${name}";
        inherit hash;
      };
      scalingFilters = pkgs.runCommand "homm3-scaling-filters" {
        inherit twoXSaI;
        ffxA = fsr1File "ffx_a.h" "sha256-9g4nIvzROYlSO5Fk13arOCs2knkXZ/O/i7GZZ/dj8/s=";
        ffxFsr1 = fsr1File "ffx_fsr1.h" "sha256-k8OSI2Lqf8mcvMaYyjDJjeT4wkbR+7CwngFd3vOM46U=";
      } ''
        mkdir -p "$out"
        {
          echo "static const char* const g_2xSaIGlsl[] = {"
          sed -n -E -f ${./cmake/2xsai-glsl.sed} "$twoXSaI"
          echo "};"
        } > "$out/2xsai_glsl.inc"
        lines() {
          echo "static const char* const $1[] = {"
          LC_ALL=C sed -f ${./cmake/shader-lines.sed} "$2"
          echo
          echo "};"
        }
        {
          lines g_ffxA "$ffxA"
          LC_ALL=C sed -E -f ${./cmake/fsr1-hd.sed} "$ffxFsr1" > ffx_fsr1.h
          lines g_ffxFsr1 ffx_fsr1.h
        } > "$out/fsr1_glsl.inc"
      '';
      # Luau runs the rules of ERA and WoG (era/README.md) and is compiled into
      # the game.
      luau = pkgs.fetchzip {
        url = "https://github.com/luau-lang/luau/archive/refs/tags/0.751.tar.gz";
        hash = "sha256-DxXIF5553e9wEQTABzwKVdsSPFC5INTsoDkWNf6If8s=";
      };
      # nixpkgs' hardening without the overflow checks the game was built without.
      linuxHardening = "bindnow format pic relro stackclashprotection strictoverflow";
      linuxEnvironment = host: ''
        export CC=${host.clang}/bin/clang CXX=${host.clang}/bin/clang++
        # The game is built without overflow checks, as it was (cmake/game.cmake).
        export NIX_HARDENING_ENABLE="${linuxHardening}"
        export HOMM3_IMGUI=${imgui}
        export HOMM3_SCALING_FILTERS=${scalingFilters}
        export HOMM3_LUAU=${luau}
        export CMAKE_PREFIX_PATH="${pkgs.lib.concatMapStringsSep ":" pkgs.lib.getDev (librariesOf host)}''${CMAKE_PREFIX_PATH:+:$CMAKE_PREFIX_PATH}"
      '';
      linuxBuild = preset: host: pkgs.writeShellApplication {
        name = "homm3-${preset}";
        runtimeInputs = linuxTools ++ [ host.clang ];
        text = ''
          if [ ! -f CMakePresets.json ] || [ ! -d src/ResourceManager ]; then
            echo "homm3-${preset}: run this in the root of the engine tree" >&2
            exit 2
          fi
          ${linuxEnvironment host}
          cmake --preset ${preset}
          cmake --build --preset ${preset} "$@"
          install -m644 -t build/${preset}/Game ${eraPack}/era.pack
          ctest --preset ${preset}
        '';
      };
      linux = linuxBuild "linux" pkgs;

      # The scripted tests (docs/hd-testing.md): `check` builds the game with
      # the test driver and runs the suites, `gametest` runs, approves and
      # compares single ones with the game `check` built.
      tester = name: script: pkgs.writeShellApplication {
        inherit name;
        runtimeInputs = linuxTools ++ [ pkgs.clang pkgs.git pkgs.coreutils ];
        text = ''
          if [ ! -f tools/${script} ] || [ ! -d tests/game ]; then
            echo "${name}: run this in the root of the engine tree" >&2
            exit 2
          fi
          ${linuxEnvironment pkgs}
          export HOMM3_TEST_GAME="''${HOMM3_TEST_GAME:-$PWD/build/test-linux/Game/heroes3}"
          exec python3 -I tools/${script} "$@"
        '';
      };
      check = tester "homm3-check" "check.py";
      gametest = tester "homm3-gametest" "gametest.py";

      # --- The browser build (docs/porting.md) -------------------------------
      #
      # Emscripten keeps a cache of the system libraries it builds. A Nix
      # build has no home for it; the app and the shell keep it in the
      # checkout's build folder.
      emscriptenHome = ''
        export HOME="$TMPDIR"
        export EM_CACHE="$TMPDIR/emscripten-cache"
      '';

      # SDL3 for the browser from nixpkgs' source, linked statically.
      sdl3Web = pkgs.stdenvNoCC.mkDerivation {
        pname = "sdl3-web";
        inherit (pkgs.sdl3) version src;
        nativeBuildInputs = [ pkgs.cmake pkgs.emscripten pkgs.ninja ];
        configurePhase = ''
          runHook preConfigure
          ${emscriptenHome}emcmake cmake -S . -B build -G Ninja \
            -DCMAKE_BUILD_TYPE=Release \
            -DCMAKE_INSTALL_PREFIX="$out" \
            -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_INSTALL=ON \
            -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF
          runHook postConfigure
        '';
        buildPhase = ''
          runHook preBuild
          cmake --build build -j"$NIX_BUILD_CORES"
          runHook postBuild
        '';
        installPhase = ''
          runHook preInstall
          cmake --install build
          runHook postInstall
        '';
      };

      # FFmpeg for a system that has none of its own, from the source of the
      # Linux build's FFmpeg, with only what the game plays: Smacker and Bink
      # movies with their sound, and the MP3 music. Both MP3 decoders are kept
      # so that the game gets the same one as on Linux, the first of the list.
      # `tools` names the cross compiler and its companions. `assembly` takes
      # the decoders' x86 code, which Linux's FFmpeg uses too: the portable C
      # code rounds a sound sample one step differently at times.
      smallFfmpeg = { pname, nativeBuildInputs, tools, targetOs, arch, environment ? "", assembly ? false }:
        pkgs.stdenv.mkDerivation {
          inherit pname;
          inherit (pkgs.ffmpeg-headless) version src;
          nativeBuildInputs = [ pkgs.gnumake pkgs.perl pkgs.pkg-config ] ++ nativeBuildInputs
            ++ pkgs.lib.optional assembly pkgs.nasm;
          configurePhase = ''
            runHook preConfigure
            ${environment}./configure \
              --prefix="$out" \
              ${tools} \
              --host-cc="$CC" \
              --target-os=${targetOs} --arch=${arch} --enable-cross-compile \
              --disable-everything --disable-programs --disable-doc --disable-debug \
              --disable-network --disable-autodetect ${if assembly then "" else "--disable-asm --disable-runtime-cpudetect"} \
              --disable-avdevice --disable-avfilter --disable-swscale \
              --disable-pthreads --disable-w32threads --disable-os2threads \
              --disable-iconv \
              --enable-static --disable-shared \
              --enable-avcodec --enable-avformat --enable-avutil --enable-swresample \
              --enable-demuxer=smacker,bink,mp3 \
              --enable-decoder=smacker,smackaud,bink,binkaudio_dct,binkaudio_rdft,mp3float,mp3,mjpeg,bmp \
              --enable-parser=mpegaudio \
              --enable-protocol=file \
              --extra-cflags=-O2
            runHook postConfigure
          '';
          enableParallelBuilding = true;
          dontStrip = true;
          dontFixup = true;
        };
      ffmpegWeb = smallFfmpeg {
        pname = "ffmpeg-web";
        nativeBuildInputs = [ pkgs.emscripten ];
        environment = emscriptenHome;
        tools = "--cc=emcc --cxx=em++ --ar=emar --ranlib=emranlib --nm=${pkgs.emscripten.llvmEnv}/bin/llvm-nm";
        targetOs = "none";
        arch = "wasm32";
      };

      # The browser build of docs/porting.md: the `wasm` preset configured
      # through emcmake, built and tested in build/wasm of this checkout.
      # The test plays the gameplay replays in a headless Chromium on the
      # installed game that HOMM3_DATA names and, when the Linux build has
      # run its gameplay test, compares the screenshots with that run's.
      # Arguments go to the build step, for example -j4.
      wasmTools = [ pkgs.cmake pkgs.ninja pkgs.emscripten pkgs.nodejs pkgs.python3 ];
      wasmEnvironment = ''
        export HOMM3_WEB_SDL3=${sdl3Web}
        export HOMM3_WEB_FFMPEG=${ffmpegWeb}
        export HOMM3_IMGUI=${imgui}
        export HOMM3_LUAU=${luau}
        export HOMM3_CHROMIUM="''${HOMM3_CHROMIUM:-${pkgs.chromium}/bin/chromium}"
        export EM_CACHE="''${EM_CACHE:-$PWD/build/emscripten-cache}"
      '';
      wasm = pkgs.writeShellApplication {
        name = "homm3-wasm";
        runtimeInputs = wasmTools;
        text = ''
          if [ ! -f CMakePresets.json ] || [ ! -d src/ResourceManager ]; then
            echo "homm3-wasm: run this in the root of the engine tree" >&2
            exit 2
          fi
          ${wasmEnvironment}
          if [ -z "''${HOMM3_WEB_REFERENCE:-}" ] && [ -d build/linux/tests/gameplay/new-1 ]; then
            export HOMM3_WEB_REFERENCE="$PWD/build/linux/tests/gameplay"
          fi
          emcmake cmake --preset wasm
          cmake --build --preset wasm "$@"
          ctest --preset wasm
        '';
      };

      # The sources of the Linux build. ERA's launcher is a program of its own.
      linuxSource = builtins.path {
        path = ./.;
        name = "homm3-linux-source";
        filter = path: type:
          let relative = pkgs.lib.removePrefix (toString ./. + "/") (toString path); in
          relative != "era/launcher" &&
          pkgs.lib.any (kept: relative == kept || pkgs.lib.hasPrefix (kept + "/") relative)
            [ "CMakeLists.txt" "cmake" "era" "include" "locales" "src" "tests" "tools" "vendor" ];
      };

      # The same build and its data-free tests in the Nix sandbox.
      linuxCheck = pkgs.clangStdenv.mkDerivation {
        pname = "homm3-linux-check";
        version = "0";
        src = linuxSource;
        nativeBuildInputs = linuxTools;
        buildInputs = linuxLibraries;
        HOMM3_IMGUI = imgui;
        HOMM3_SCALING_FILTERS = scalingFilters;
        HOMM3_LUAU = luau;
        hardeningDisable = [ "fortify" "stackprotector" ];
        cmakeFlags = [ "-DHOMM3_PLATFORM=Linux" "-DHOMM3_WARNINGS_AS_ERRORS=ON" "-DHOMM3_DATA=" ];
        doCheck = true;
        installPhase = ''
          install -Dm755 tests/homm3_platform_tests "$out/bin/homm3_platform_tests"
          install -Dm755 tests/homm3_resources "$out/bin/homm3_resources"
        '';
      };

      # One program alone, built in the store. Its symbols stay, so that a
      # crash report's backtrace names the program's functions.
      linuxProgram = { pname, target, file }: pkgs.clangStdenv.mkDerivation {
        inherit pname;
        version = "new-world";
        src = linuxSource;
        nativeBuildInputs = linuxTools;
        buildInputs = linuxLibraries;
        HOMM3_IMGUI = imgui;
        HOMM3_SCALING_FILTERS = scalingFilters;
        HOMM3_LUAU = luau;
        hardeningDisable = [ "fortify" "stackprotector" ];
        cmakeBuildType = "RelWithDebInfo";
        cmakeFlags = [ "-DHOMM3_PLATFORM=Linux" "-DHOMM3_WARNINGS_AS_ERRORS=ON" "-DHOMM3_DATA=" ];
        ninjaFlags = [ target ];
        dontStrip = true;
        installPhase = ''
          install -Dm755 -t "$out/bin" ${file}
        '';
      };
      heroes3 = (linuxProgram { pname = "heroes3"; target = "Heroes3"; file = "Game/heroes3"; }).overrideAttrs (game: {
        installPhase = game.installPhase + ''
          install -Dm644 -t "$out/bin" ${eraPack}/era.pack
        '';
      });

      # The rules themselves: a pack that the game reads beside the program,
      # and era.example, which lists their features. luau-analyze checks the
      # types of every rule first.
      luauAnalyze = pkgs.clangStdenv.mkDerivation {
        pname = "luau-analyze";
        version = "0.751";
        src = luau;
        nativeBuildInputs = [ pkgs.cmake pkgs.ninja ];
        cmakeFlags = [ "-DLUAU_BUILD_TESTS=OFF" ];
        ninjaFlags = [ "Luau.Analyze.CLI" ];
        installPhase = ''
          install -Dm755 -t "$out/bin" luau-analyze
        '';
      };
      eraPack = pkgs.clangStdenv.mkDerivation {
        pname = "era-pack";
        version = "new-world";
        # The rules take the names of numbers from the game's sources.
        src = pkgs.lib.fileset.toSource {
          root = ./.;
          fileset = pkgs.lib.fileset.unions [
            (pkgs.lib.fileset.difference ./era ./era/launcher)
            ./include ./src/Game ./src/Editor
          ];
        };
        cmakeDir = "../era";
        nativeBuildInputs = [ pkgs.cmake pkgs.ninja pkgs.python3 luauAnalyze ];
        HOMM3_LUAU = luau;
        installPhase = ''
          export HOME="$TMPDIR"
          mkdir -p "$out"
          python3 -B ../era/pack.py --linker ./EraLink --output "$out/era.pack" --profile "$out/era.example"
        '';
      };
      # The mods' pictures, sounds and texts, from the projects that publish them.
      eraResources = import ./era/resources.nix { inherit pkgs; };
      # The two editors (docs/editors.md), with the licences that ask for their
      # text with every copy.
      linuxEditor = arguments: (linuxProgram arguments).overrideAttrs (program: {
        installPhase = program.installPhase + ''
          install -Dm644 -t "$out/share/licenses/${arguments.pname}" licences/*
        '';
      });
      mapEditor = linuxEditor {
        pname = "heroes3-map-editor"; target = "MapEditor"; file = "Editor/heroes3-map-editor";
      };
      campaignEditor = linuxEditor {
        pname = "heroes3-campaign-editor"; target = "CampaignEditor"; file = "CampaignEditor/heroes3-campaign-editor";
      };

      # --- Windows (docs/porting.md) -----------------------------------------
      #
      # The same game for 64-bit Windows, cross-compiled with llvm-mingw:
      # MinGW-w64 with Clang and its C++ library, the compiler family of the
      # Linux and browser builds. nixpkgs' own LLVM toolchain for Windows does
      # not build at this revision, so the project's release is taken, the one
      # tools/windows/build.sh uses on a Mac. SDL3 and FFmpeg are linked
      # statically, so the result is one program beside the game's data.
      llvmMingw = pkgs.stdenv.mkDerivation {
        pname = "llvm-mingw";
        version = "20261215";
        src = pkgs.fetchurl {
          url = "https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/llvm-mingw-20261215-ucrt-ubuntu-22.04-x86_64.tar.xz";
          sha256 = "7f4e94c4c3a22644d55d161c15c3c0cb4aae2373a83af87e460bb8c0af7058be";
        };
        nativeBuildInputs = [ pkgs.autoPatchelfHook ];
        buildInputs = [ pkgs.stdenv.cc.cc.lib pkgs.zlib pkgs.zstd ];
        # The debugger's Python and XML libraries, which no build here uses.
        autoPatchelfIgnoreMissingDeps = true;
        dontConfigure = true;
        dontBuild = true;
        dontStrip = true;
        installPhase = ''
          mkdir -p "$out"
          cp -R . "$out/"
        '';
      };
      windowsToolchain = ./cmake/mingw-w64.cmake;
      sdl3Windows = pkgs.stdenvNoCC.mkDerivation {
        pname = "sdl3-windows";
        inherit (pkgs.sdl3) version src;
        nativeBuildInputs = [ pkgs.cmake pkgs.ninja llvmMingw ];
        configurePhase = ''
          runHook preConfigure
          cmake -S . -B build -G Ninja \
            -DCMAKE_TOOLCHAIN_FILE=${windowsToolchain} \
            -DCMAKE_BUILD_TYPE=Release \
            -DCMAKE_INSTALL_PREFIX="$out" \
            -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_INSTALL=ON \
            -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF
          runHook postConfigure
        '';
        buildPhase = ''
          runHook preBuild
          cmake --build build -j"$NIX_BUILD_CORES"
          runHook postBuild
        '';
        installPhase = ''
          runHook preInstall
          cmake --install build
          runHook postInstall
        '';
        dontStrip = true;
        dontFixup = true;
      };
      ffmpegWindows = smallFfmpeg {
        pname = "ffmpeg-windows";
        nativeBuildInputs = [ llvmMingw ];
        tools = "--cc=x86_64-w64-mingw32-clang --cxx=x86_64-w64-mingw32-clang++ --ar=llvm-ar --ranlib=llvm-ranlib --nm=llvm-nm --strip=llvm-strip --windres=x86_64-w64-mingw32-windres";
        targetOs = "mingw32";
        arch = "x86_64";
        assembly = true;
      };
      windows = pkgs.stdenvNoCC.mkDerivation {
        pname = "heroes3-windows";
        version = "new-world";
        src = linuxSource;
        nativeBuildInputs = linuxTools ++ [ llvmMingw ];
        HOMM3_IMGUI = imgui;
        HOMM3_SCALING_FILTERS = scalingFilters;
        HOMM3_LUAU = luau;
        configurePhase = ''
          runHook preConfigure
          cmake -S . -B build -G Ninja \
            -DCMAKE_TOOLCHAIN_FILE=${windowsToolchain} \
            -DCMAKE_BUILD_TYPE=RelWithDebInfo \
            -DCMAKE_PREFIX_PATH="${sdl3Windows};${ffmpegWindows}" \
            -DHOMM3_PLATFORM=Windows -DHOMM3_WARNINGS_AS_ERRORS=ON -DHOMM3_DATA=
          runHook postConfigure
        '';
        buildPhase = ''
          runHook preBuild
          cmake --build build -j"$NIX_BUILD_CORES"
          runHook postBuild
        '';
        # The game, the editors and the tests come from one build.
        outputs = [ "out" "mapEditor" "campaignEditor" "tests" ];
        dontStrip = true;
        dontFixup = true;
        # A library that is not Windows' own would be a "missing DLL" on the
        # player's computer. api-ms-win-crt-* is the C runtime of Windows 10
        # and later.
        installPhase = ''
          runHook preInstall
          install -Dm755 "build/Game/Heroes III.exe" "$out/bin/Heroes III.exe"
          install -Dm644 -t "$out/bin" ${eraPack}/era.pack
          install -Dm755 -t "$mapEditor/bin" "build/Editor/Heroes III Map Editor.exe"
          install -Dm755 -t "$campaignEditor/bin" "build/CampaignEditor/Heroes III Campaign Editor.exe"
          install -Dm644 -t "$mapEditor/bin/licences" build/licences/*
          install -Dm644 -t "$campaignEditor/bin/licences" build/licences/*
          mkdir -p "$tests/bin"
          cp build/tests/*.exe build/Dialogs/tests/*.exe "$tests/bin/"
          for program in "$out"/bin/*.exe "$mapEditor"/bin/*.exe "$campaignEditor"/bin/*.exe "$tests"/bin/*.exe; do
            for dll in $(llvm-objdump -p "$program" | sed -n 's/^[[:space:]]*DLL Name: //p' | tr 'A-Z' 'a-z'); do
              case $dll in
                advapi32.dll | bcrypt.dll | cfgmgr32.dll | gdi32.dll | hid.dll | imm32.dll | kernel32.dll \
                  | ntdll.dll | ole32.dll | oleaut32.dll | setupapi.dll | shell32.dll | user32.dll \
                  | version.dll | winmm.dll | api-ms-win-crt-*) ;;
                *) echo "$program imports $dll, which is not a library of Windows" >&2; exit 1 ;;
              esac
            done
          done
          runHook postInstall
        '';
      };

      # `nix run .#play`: the game in a window, on the installed game that
      # the first argument, HOMM3_DATA or the last start named.
      play = pkgs.writeShellApplication {
        name = "homm3-play";
        runtimeInputs = [ pkgs.coreutils pkgs.findutils pkgs.gzip ];
        text = ''
          config="''${XDG_CONFIG_HOME:-$HOME/.config}/homm3"
          remembered="$config/installed-game"
          user="''${HOMM3_USER_DATA:-''${XDG_DATA_HOME:-$HOME/.local/share}/homm3}"

          usage() {
            cat <<EOF
          Heroes of Might and Magic III Complete on Linux.

            nix run .#play [-- /path/to/Heroes3]    play; the folder is remembered
            nix run .#play -- --replay SESSION      watch a recorded session again
            nix run .#play -- --replay SESSION --fast

          The installed game is the folder with Data, Maps and MP3 of the GOG
          or Steam release. Saved games, settings and the recorded sessions
          are in $user.
          EOF
          }

          # A file in the folder below, whatever the case of the names.
          found() {
            [ -n "$(find "$1" -mindepth 2 -maxdepth 2 -ipath "*/data/$2" -print -quit 2>/dev/null)" ]
          }

          # Why the folder is not an installed Complete, or nothing.
          problem() {
            if [ ! -d "$1" ]; then
              echo "$1 is not a folder."
              return
            fi
            local missing=""
            for file in h3bitmap.lod h3sprite.lod heroes3.snd video.vid h3ab_bmp.lod; do
              found "$1" "$file" || missing="$missing $file"
            done
            if [ -n "$missing" ]; then
              echo "$1 has no Data folder with these files of Heroes III Complete:$missing"
            fi
          }

          data=""
          replay=""
          fast=""
          while [ $# -gt 0 ]; do
            case "$1" in
              -h|--help) usage; exit 0 ;;
              --replay) replay="''${2:-}"; shift 2 || { usage >&2; exit 2; } ;;
              --fast) fast=1; shift ;;
              # A folder, or what looks like a path rather than the game's own
              # switches such as /s0 (no sound) and /i0 (no intro).
              *) if [ -z "$data" ] && { [ -d "$1" ] || [[ "$1" == */*/* || "$1" == .* ]]; }; then
                   data="$1"; shift
                 else
                   break
                 fi ;;
            esac
          done
          from="the command line"
          if [ -z "$data" ] && [ -n "''${HOMM3_DATA:-}" ]; then data="$HOMM3_DATA"; from="HOMM3_DATA"; fi
          if [ -z "$data" ] && [ -f "$remembered" ]; then data="$(cat "$remembered")"; from="$remembered"; fi
          if [ -z "$data" ]; then
            for candidate in \
                "$HOME/.local/share/Steam/steamapps/common/Heroes Of Might And Magic III" \
                "$HOME/.steam/steam/steamapps/common/Heroes Of Might And Magic III" \
                "$HOME/GOG Games/HoMM 3 Complete" \
                "$HOME/Games/Heroes of Might and Magic 3 Complete"; do
              if [ -z "$(problem "$candidate")" ]; then data="$candidate"; from="a search"; break; fi
            done
          fi
          # HOMM3_DATA may name the Data folder itself.
          case "''${data,,}" in */data|*/data/) data="$(dirname "$data")" ;; esac
          if [ -z "$data" ]; then
            echo "homm3-play: the installed game was not found." >&2
            echo >&2
            usage >&2
            exit 2
          fi
          why="$(problem "$data")"
          if [ -n "$why" ]; then
            echo "homm3-play: $why (from $from)" >&2
            echo >&2
            usage >&2
            exit 2
          fi
          data="$(cd "$data" && pwd)"
          mkdir -p "$config"
          printf '%s\n' "$data" > "$remembered"
          export HOMM3_DATA="$data"

          if [ -n "$replay" ]; then
            if [ ! -f "$replay/input.replay.gz" ] || [ ! -d "$replay/start" ]; then
              echo "homm3-play: $replay is not a session folder (input.replay.gz and start/)" >&2
              exit 2
            fi
            scratch="$(mktemp -d "''${TMPDIR:-/tmp}/homm3-replay.XXXXXX")"
            trap 'rm -rf "$scratch"' EXIT
            cp -r "$replay/start/." "$scratch/"
            echo "homm3-play: replaying $replay in $scratch"
            HOMM3_USER_DATA="$scratch" HOMM3_INPUT_REPLAY="$replay/input.replay.gz" \
              HOMM3_REPLAY_PACE="$([ -n "$fast" ] && echo 0 || echo 1)" \
              ${heroes3}/bin/heroes3 "$@"
            exit $?
          fi
          echo "homm3-play: $data; saves, settings and sessions in $user"
          exec ${heroes3}/bin/heroes3 "$@"
        '';
      };

      # The timing and picture comparison with the original game
      # (tests/feel): our probe DLL for it, and the runner with Wine, a
      # virtual display and Python.
      feelProbe = pkgs.pkgsCross.mingw32.stdenv.mkDerivation {
        name = "homm3-feel-probe";
        src = ./tests/feel/probe;
        makeFlags = [ "CC=i686-w64-mingw32-gcc" "PREFIX=$(out)" ];
      };
      feelPython = pkgs.python3.withPackages (python: [ python.numpy python.pillow python.xlib ]);
      feelTools = [ feelPython pkgs.wineWow64Packages.staging pkgs.xorg-server ];
      feelEnvironment = ''
        export HOMM3_FEEL_PROBE=${feelProbe}/bin
      '';
      feel = pkgs.writeShellApplication {
        name = "homm3-feel";
        runtimeInputs = feelTools;
        text = ''
          if [ ! -f tests/feel/feel.py ]; then
            echo "homm3-feel: run this in the root of the engine tree" >&2
            exit 2
          fi
          ${feelEnvironment}
          exec python3 -B tests/feel/feel.py "$@"
        '';
      };

      # `nix run .`: the game and its two editors for Linux and for Windows,
      # built in the store from this tree. Publication runs it with `all`,
      # which means the same.
      both = pkgs.writeShellApplication {
        name = "homm3-build";
        text = ''
          if [ "$#" -gt 1 ] || [ "''${1:-all}" != all ]; then
            echo "usage: nix run . [-- all]    the game and its editors for Linux and for Windows" >&2
            exit 2
          fi
          if [ ! -f CMakePresets.json ] || [ ! -d src/Game ]; then
            echo "homm3-build: run this in the root of the engine tree" >&2
            exit 2
          fi
          mkdir -p build/windows
          install -m755 "${windows}/bin/Heroes III.exe" \
            "${windows.mapEditor}/bin/Heroes III Map Editor.exe" \
            "${windows.campaignEditor}/bin/Heroes III Campaign Editor.exe" build/windows/
          install -Dm644 -t build/windows/licences ${windows.mapEditor}/bin/licences/*
          install -m644 -t build/windows ${eraPack}/era.pack
          echo "Built ${heroes3}/bin/heroes3 (nix run .#play)"
          echo "Built ${mapEditor}/bin/heroes3-map-editor (nix run .#map-editor)"
          echo "Built ${campaignEditor}/bin/heroes3-campaign-editor (nix run .#campaign-editor)"
          echo "Built build/windows/Heroes III.exe"
          echo "Built build/windows/Heroes III Map Editor.exe"
          echo "Built build/windows/Heroes III Campaign Editor.exe"
          echo "The licences in build/windows/licences belong to every copy of the editors"
        '';
      };
    in {
      packages.${system} = {
        default = both;
        inherit linux wasm heroes3 windows play feel check gametest;
        map-editor = mapEditor;
        map-editor-windows = windows.mapEditor;
        campaign-editor = campaignEditor;
        campaign-editor-windows = windows.campaignEditor;
        feel-probe = feelProbe;
        era-pack = eraPack;
        inherit (eraResources) era-source era-resource-payload era-launcher-theme era-resources;
        sdl3-web = sdl3Web;
        ffmpeg-web = ffmpegWeb;
      };

      apps.${system} = {
        default = { type = "app"; program = "${both}/bin/homm3-build"; };
        linux = { type = "app"; program = "${linux}/bin/homm3-linux"; };
        wasm = { type = "app"; program = "${wasm}/bin/homm3-wasm"; };
        check = { type = "app"; program = "${check}/bin/homm3-check"; };
        gametest = { type = "app"; program = "${gametest}/bin/homm3-gametest"; };
        play = { type = "app"; program = "${play}/bin/homm3-play"; };
        map-editor = { type = "app"; program = "${mapEditor}/bin/heroes3-map-editor"; };
        campaign-editor = { type = "app"; program = "${campaignEditor}/bin/heroes3-campaign-editor"; };
        feel = { type = "app"; program = "${feel}/bin/homm3-feel"; };
        install-era-resources = { type = "app"; program = "${eraResources.era-resources}/bin/install-era-resources"; };
      };

      checks.${system}.linux = linuxCheck;

      devShells.${system} = rec {
        # `cmake --preset linux` with Clang.
        default = linux;
        linux = (pkgs.mkShell.override { stdenv = pkgs.clangStdenv; }) {
          name = "homm3-linux";
          nativeBuildInputs = linuxTools;
          buildInputs = linuxLibraries;
          HOMM3_IMGUI = imgui;
          HOMM3_SCALING_FILTERS = scalingFilters;
          HOMM3_LUAU = luau;
          hardeningDisable = [ "fortify" "stackprotector" ];
        };
        # era/names and era/pack.py by hand.
        era = linux.overrideAttrs (shell: {
          name = "homm3-era";
          nativeBuildInputs = shell.nativeBuildInputs
            ++ [ luauAnalyze (pkgs.python3.withPackages (packages: [ packages.libclang ])) ];
          LIBCLANG_PATH = "${pkgs.llvmPackages.clang-unwrapped.lib}/lib";
        });
        # tests/feel by hand.
        feel = pkgs.mkShell {
          name = "homm3-feel";
          packages = feelTools;
          shellHook = feelEnvironment;
        };
        # `emcmake cmake --preset wasm`, with the browser for the test.
        wasm = pkgs.mkShell {
          name = "homm3-wasm";
          packages = wasmTools ++ [ pkgs.chromium ];
          shellHook = wasmEnvironment;
        };
      };
    };
}
