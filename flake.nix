{
  description = "PowerCLI - PowerToys for Linux";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
  };

  outputs = { self, nixpkgs }: {
    devShells.x86_64-linux.default = let
      pkgs = nixpkgs.legacyPackages.x86_64-linux;
    in pkgs.mkShell {
      packages = with pkgs; [
        cmake
        pkg-config
        gcc

        qt6.qtbase
        qt6.qttools
        qt6.qtwayland

        tesseract5
        leptonica

        sqlite

        grim
        slurp
        wl-clipboard
        gnome-screenshot
      ];

      shellHook = ''
        echo "PowerCLI dev environment ready"
        export QT_QPA_PLATFORM=wayland
      '';
    };
  };
}
