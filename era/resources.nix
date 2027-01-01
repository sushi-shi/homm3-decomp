{ pkgs }:
let
  # The same ERA Project revision as era/ports.tsv (2.306).
  era-revision = "a7e29ec3258c34e0750dd2654514a0845c085f91";
  era-source = pkgs.fetchgit {
    url = "https://github.com/ERA-Projects/era-project-eng.git";
    rev = era-revision;
    hash = "sha256-piVQlIi6B2DMQ7RsTCnc7rmLNSweFWCcAG8A+PagtQY=";
    nonConeMode = true;
    sparseCheckout = [
      "/LICENSE"
      "/Mods/*/[Dd]ata/*.pac"
      "/Mods/*/[Dd]ata/*.snd"
      "/Mods/*/[Dd]ata/*.vid"
      "/Mods/*/[Dd]ata/*.zip"
      "/Mods/*/[Dd]ata/Buttons/*.btn"
      "/Mods/*/[Dd]ata/objects/*.txt"
      "/Mods/*/[Dd]ata/s/pic/*.jpg"
      "/Mods/*/[Ll]ang/**/*.json"
      "/Mods/*/[Ll]ang/*.txt"
      "/Mods/*/mp3/*.mp3"
      "/Mods/*/mod.json"
      "!/Mods/Unleashed Editor/"
    ];
  };

  # Keep the large existing data download intact when adding the eight
  # Chronicles campaigns, native WoG labels and WoGification pictures.
  era-extra-data = pkgs.fetchgit {
    url = "https://github.com/ERA-Projects/era-project-eng.git";
    rev = era-revision;
    hash = "sha256-ssQ82Bx0bUi+tC6kQO4bl7hOWurU007AQZ/19oNbAz4=";
    nonConeMode = true;
    sparseCheckout = [
      "/Mods/WoG/Maps/*.h3c"
      "/Mods/WoG/Data/zvs/Lib1.res/txtres.txt"
      "/Mods/WoG/Data/zvs/Lib1.res/wogoption.bmp"
      "/Mods/WoG/Data/zvs/Lib1.res/wogoption2.bmp"
    ];
  };

  # Heroes Launcher stores its artwork in the release, not its git tree.
  # The 1.0.5 artwork includes the lettering used by the 2024 Play screen.
  launcher-release = pkgs.fetchurl {
    url = "https://github.com/HeroesLauncher/heroeslauncher/releases/download/1.0.5/HeroesLauncher-1.0.5.exe";
    hash = "sha256-796xW5fxoJ8x77SeMjZDtGXfTSJfwcCyzdDAVIbgwto=";
  };
  launcher-license = pkgs.fetchurl {
    url = "https://raw.githubusercontent.com/HeroesLauncher/heroeslauncher/63f4134d90a0b751a2fd16bf1ede383f501ac0fc/LICENSE";
    hash = "sha256-hTvKT3Gka05ass040K73DKx0Iybi2MbU4dsA8nYaqS4=";
  };

  font-license = pkgs.fetchurl {
    url = "https://raw.githubusercontent.com/notofonts/noto-fonts/ffebf8c1ee449e544955a7e813c54f9b73848eac/LICENSE";
    hash = "sha256-DauS0FRPeyM0A/FLhKZjvb+nRpgu2mKef0+f/hsDb+s=";
  };

  era-launcher-theme = pkgs.runCommand "era-launcher-theme-1.0.5" {
    nativeBuildInputs = [ pkgs._7zz pkgs.python3 ];
  } ''
    # Treat both layers as archives. Never run the installer or its scripts.
    7zz e -bd -y ${launcher-release} '$PLUGINSDIR/app-64.7z'
    7zz e -bd -y app-64.7z resources/app.asar
    python3 ${./resources/theme.py} app.asar "$out"
    install -m 0444 ${launcher-license} "$out/LICENSE"
    install -m 0444 ${font-license} "$out/OFL.txt"
  '';

  era-resource-payload = pkgs.stdenvNoCC.mkDerivation {
    pname = "era-resource-payload";
    version = builtins.substring 0 12 era-revision;
    src = era-source;
    nativeBuildInputs = [ pkgs.python3 ];
    dontConfigure = true;
    dontBuild = true;
    installPhase = ''
      cp -r ${era-extra-data}/Mods/WoG/Maps Mods/WoG/Maps
      cp -r ${era-extra-data}/Mods/WoG/Data/zvs Mods/WoG/Data/zvs
      python3 ${./resources/payload.py} . ${era-launcher-theme} "$out" ${era-revision}
    '';
  };

  era-resources = pkgs.writeShellApplication {
    name = "install-era-resources";
    runtimeInputs = [ pkgs.python3 ];
    text = ''
      export H3ERA_RESOURCE_PAYLOAD=${era-resource-payload}
      exec python3 ${./resources/install.py} "$@"
    '';
  };
in {
  inherit era-source era-launcher-theme era-resource-payload era-resources;
}
