{ pkgs ? import <nixpkgs> {} }:

# The GUI loads its display and driver libraries dynamically.
pkgs.mkShell {
  packages = with pkgs; [
    cargo
    rustc
    pkg-config
    wineWow64Packages.staging
  ];
  LD_LIBRARY_PATH = pkgs.lib.makeLibraryPath (with pkgs; [
    libGL
    libx11
    libxcursor
    libxi
    libxkbcommon
    libxrandr
    vulkan-loader
    wayland
  ]);
}
