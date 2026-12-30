{
  description = "Heroes of Might and Magic III Complete for Win32 with VC6 or C++17";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/64c08a7ca051951c8eae34e3e3cb1e202fe36786";

  outputs = { self, nixpkgs }:
    let
      system = "x86_64-linux";
      pkgs = import nixpkgs { inherit system; };
      release = "https://github.com/sushi-shi/homm3-decomp/releases/download/toolchain-vc6-sp3";

      # A release archive with one top directory, unpacked into the store.
      unpack = name: url: sha256: pkgs.runCommand name {
        src = pkgs.fetchurl { inherit url sha256; };
      } ''
        mkdir -p "$out"
        tar xf "$src" -C "$out" --strip-components=1
      '';

      # Visual C++ 6.0 SP3 with the DirectX 7 SDK (September 1999) laid over
      # its DirectX 5 files, as published with the decompilation.
      toolchain = unpack "homm3-toolchain-vc6-sp3" "${release}/homm3-toolchain-vc6-sp3.tar.xz"
        "9fd1b3b3df143b03a5f9f50184058b9d2edfc02d0520a71164e9d1866ed61bc9";

      # The MFC 4.2 SP3 headers and library the editors use ahead of the
      # toolchain's own MFC.
      mfc = unpack "homm3-mfc42-sp3" "${release}/homm3-mfc42-sp3.tar.xz"
        "9d76a8054fb74d2ba5258c5a3671659ca90656e3de1860ede69432c32088352a";

      # 2xSaI by Derek Liauw Kie Fa, as VisualBoyAdvance-M 2.1.4 carries it
      # (GPL-2.0-or-later), for the game's "BSA" filters. It is not part of
      # this tree: the build fetches the file, puts the HD edition's colour
      # test and averages in with our own edit, and compiles it in.
      twoXSaISource = pkgs.fetchurl {
        url = "https://raw.githubusercontent.com/visualboyadvance-m/visualboyadvance-m/09fbcbac07148ea32add848722dab34a7eb4f6b5/src/filters/2xSaI.cpp";
        sha256 = "01y0qiak6y787r99cbgq581wqvw23jw0gpv7z9w94bgsghk1vf2y";
      };
      twoXSaI = pkgs.runCommand "homm3-2xsai-hd" { src = twoXSaISource; } ''
        mkdir -p "$out"
        sed -E -f ${./cmake/2xsai-hd.sed} "$src" > "$out/2xSaI.cpp"
      '';
      # The same file for the OpenGL modes: its decisions as a shader, in
      # the lines of a C array.
      twoXSaIGlsl = pkgs.runCommand "homm3-2xsai-glsl" { src = twoXSaISource; } ''
        mkdir -p "$out"
        {
          echo "static const char* const g_2xSaIGlsl[] = {"
          sed -n -E -f ${./cmake/2xsai-glsl.sed} "$src"
          echo "};"
        } > "$out/2xsai_glsl.inc"
      '';

      # AMD FidelityFX Super Resolution 1.0.2 (MIT) for the filters FSR and
      # RCAS of the OpenGL modes. Not part of this tree either: the two
      # headers are compiled in as text, licence included, with one edit
      # (cmake/fsr1-hd.sed) that gives RCAS the HD edition's limits;
      # openglshaders.cpp puts the edition's exact divisions between them.
      fsr1File = name: hash: pkgs.fetchurl {
        url = "https://raw.githubusercontent.com/GPUOpen-Effects/FidelityFX-FSR/v1.0.2/ffx-fsr/${name}";
        inherit hash;
      };
      ffxA = fsr1File "ffx_a.h" "sha256-9g4nIvzROYlSO5Fk13arOCs2knkXZ/O/i7GZZ/dj8/s=";
      ffxFsr1 = fsr1File "ffx_fsr1.h" "sha256-k8OSI2Lqf8mcvMaYyjDJjeT4wkbR+7CwngFd3vOM46U=";
      fsr1Glsl = pkgs.runCommand "homm3-fsr1-glsl" { inherit ffxA ffxFsr1; } ''
        mkdir -p "$out"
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

      tools = [ pkgs.cmake pkgs.ninja pkgs.python3 ];
      wine = pkgs.wineWow64Packages.staging;
      llvmTools = with pkgs.llvmPackages_21; [ clang-unwrapped llvm lld ];

      sdk = ''
        export HOMM3_MSVC_DIR="${toolchain}/msvc"
        export HOMM3_MSVC_OVERLAYS="${mfc}"
      '';
      wineEnv = ''
        export WINEPREFIX="$PWD/build/wineprefix"
        export WINEDEBUG="''${WINEDEBUG:--all}"
        export WINEDLLOVERRIDES="''${WINEDLLOVERRIDES:-mscoree,mshtml=}"
      '';

      # Keep the two toolchains in separate CMake caches. Both accept the
      # same selection of programs and optional original artwork.
      build = cxx17: pkgs.writeShellApplication {
        name = "homm3-build";
        runtimeInputs = tools ++ (if cxx17 then llvmTools else [ wine ]);
        text = ''
          if [ ! -f CMakeLists.txt ] || [ ! -f tools/retail_inputs.py ] || [ ! -d src/Game ]; then
            echo "homm3-build: run this in the root of the engine tree" >&2
            exit 2
          fi
          dir=${if cxx17 then "build/cxx17" else "build"}
          mkdir -p "$dir"
          ${sdk}
          ${pkgs.lib.optionalString (!cxx17) wineEnv}
          names="game, h3maped, h3ccmped or all"
          declare -A exe=()
          check=ON
          if [ "$#" -eq 0 ]; then
            set -- game
          fi
          for argument in "$@"; do
            case "$argument" in
              -h | --help)
                echo "usage: nix run .${pkgs.lib.optionalString cxx17 "#cxx17"} -- [game | h3maped | h3ccmped | all | /path/to/executable]..."
                exit 0 ;;
              all) keys=(game h3maped h3ccmped) ;;
              game | heroes3 | HEROES3) keys=(game) ;;
              h3maped | maped | mapeditor) keys=(h3maped) ;;
              h3ccmped | ccmped | campaigneditor) keys=(h3ccmped) ;;
              *)
                if [ ! -f "$argument" ]; then
                  echo "homm3-build: $argument is neither a program ($names) nor a file" >&2
                  exit 2
                fi
                found=$(python3 tools/retail_inputs.py --identify "$argument")
                key=''${found% *}
                if [ -n "''${exe[$key]:-}" ]; then
                  echo "homm3-build: two executables of $key: ''${exe[$key]} and $argument" >&2
                  exit 2
                fi
                exe[$key]=$(realpath "$argument")
                if [ "''${found#* }" != pinned ]; then
                  check=OFF
                fi
                continue ;;
            esac
            for key in "''${keys[@]}"; do
              exe[$key]=''${exe[$key]:-}
            done
          done
          options=(-DHOMM3_CHECK_EXECUTABLES="$check"
                   -DHOMM3_CXX17=${if cxx17 then "ON" else "OFF"}
                   -DHOMM3_WARNINGS_AS_ERRORS=ON
                   -DHOMM3_MSVC_DIR="$HOMM3_MSVC_DIR"
                   -DHOMM3_MSVC_OVERLAYS="$HOMM3_MSVC_OVERLAYS"
                   -DHOMM3_2XSAI_SOURCE="${twoXSaI}/2xSaI.cpp"
                   -DHOMM3_2XSAI_GLSL="${twoXSaIGlsl}/2xsai_glsl.inc"
                   -DHOMM3_FSR1_GLSL="${fsr1Glsl}/fsr1_glsl.inc")
          targets=()
          built=()
          for key in game h3maped h3ccmped; do
            options+=("-DHOMM3_''${key^^}_EXE=''${exe[$key]:-}")
            if [ -v "exe[$key]" ]; then
              case $key in
                game) targets+=(Heroes3); built+=("$dir"/src/Game/HEROES3.EXE) ;;
                h3maped) targets+=(MapEditor); built+=("$dir"/src/Editor/h3maped.exe) ;;
                h3ccmped) targets+=(CampaignEditor)
                          built+=("$dir"/src/CampaignEditor/h3ccmped.exe) ;;
              esac
              if [ -z "''${exe[$key]}" ]; then
                built[-1]+=" (placeholder pictures)"
              fi
            fi
          done
          cmake -S . -B "$dir" -G Ninja "''${options[@]}"
          cmake --build "$dir" --target "''${targets[@]}"
          printf 'Built %s\n' "''${built[@]}"
        '';
      };

      vc6 = build false;
      cxx17 = build true;
      app = package: { type = "app"; program = "${package}/bin/homm3-build"; };

      # The game tests (docs/hd-testing.md): `check` builds and runs them,
      # `gametest` runs, approves and cleans up single suites.
      testInputs = tools ++ llvmTools ++ [ wine pkgs.xvfb pkgs.coreutils ];
      tester = name: script: pkgs.writeShellApplication {
        inherit name;
        runtimeInputs = testInputs;
        text = ''
          if [ ! -f tools/${script} ] || [ ! -d tests/game ]; then
            echo "${name}: run this in the root of the engine tree" >&2
            exit 2
          fi
          ${sdk}
          export HOMM3_2XSAI_SOURCE="${twoXSaI}/2xSaI.cpp"
          export HOMM3_2XSAI_GLSL="${twoXSaIGlsl}/2xsai_glsl.inc"
          export HOMM3_FSR1_GLSL="${fsr1Glsl}/fsr1_glsl.inc"
          exec python3 -I tools/${script} "$@"
        '';
      };
      check = tester "homm3-check" "check.py";
      gametest = tester "homm3-gametest" "gametest.py";
    in {
      packages.${system} = {
        default = vc6;
        inherit vc6 cxx17 check gametest;
      };

      apps.${system} = {
        default = app vc6;
        vc6 = app vc6;
        cxx17 = app cxx17;
        check = { type = "app"; program = "${check}/bin/homm3-check"; };
        gametest = { type = "app"; program = "${gametest}/bin/homm3-gametest"; };
      };

      devShells.${system}.default = pkgs.mkShell {
        name = "homm3-engine";
        packages = tools ++ llvmTools ++ [ wine pkgs.xvfb ];
        shellHook = sdk + wineEnv;
      };
    };
}
