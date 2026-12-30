{
  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs =
    { self, nixpkgs }:
    let
      build =
        pkgs:
        with pkgs;
        stdenv.mkDerivation {
          pname = "pcmanfm";
          version = "1.4.0";
          src = self;

          nativeBuildInputs = [
            meson
            ninja
            pkg-config
            gettext
            glib
            wrapGAppsHook3
          ];
          buildInputs = [
            glib
            gtk3
            libarchive
            libexif
            menu-cache
          ];
          mesonBuildType = "release";

          meta = {
            description = "Trimmed GTK3 fork of PCManFM with archive browsing";
            homepage = "https://github.com/aniruddhgutta/pcmanfm";
            license = lib.licenses.gpl2Plus;
            platforms = lib.platforms.linux;
            mainProgram = "pcmanfm";
          };
        };
      eachSystem =
        f:
        nixpkgs.lib.genAttrs [ "x86_64-linux" "aarch64-linux" ] (
          system: f nixpkgs.legacyPackages.${system}
        );
    in
    {
      overlays.default = final: _: { pcmanfm = build final; };
      packages = eachSystem (pkgs: {
        default = build pkgs;
      });
    };
}
