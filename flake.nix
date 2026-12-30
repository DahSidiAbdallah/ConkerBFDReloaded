{
  description = "Conker's Bad Fur Day: Reloaded packaged for Nix";

  inputs.nixpkgs.url = "github:nixos/nixpkgs/nixos-unstable";

  outputs =
    { nixpkgs, ... }:
    let
      supportedSystems = [ "x86_64-linux" ];
      forAllSystems = nixpkgs.lib.genAttrs supportedSystems;

      # Packages the released Linux build. Building from source needs code translated from
      # the game's ROM, which can't be distributed, so it can't be done in a Nix build.
      package =
        {
          autoPatchelfHook,
          copyDesktopItems,
          fetchurl,
          freetype,
          glib,
          gtk3,
          lib,
          makeDesktopItem,
          makeWrapper,
          SDL2,
          stdenv,
          vulkan-loader,
          wrapGAppsHook3,
          zenity,
          zlib,
        }:

        stdenv.mkDerivation (finalAttrs: {
          pname = "conkerbfdreloaded";
          version = "1.4.13";

          src = fetchurl {
            url = "https://github.com/DahSidiAbdallah/ConkerBFDReloaded/releases/download/v${finalAttrs.version}/ConkerBFDReloaded-v${finalAttrs.version}-Linux.tar.gz";
            hash = "sha256-z8ybhIXNPkZRqaoOCDENI+RIRd8YTFQ/2ssKZ/BB5iU=";
          };

          nativeBuildInputs = [
            autoPatchelfHook
            copyDesktopItems
            makeWrapper
            wrapGAppsHook3
          ];

          buildInputs = [
            freetype
            glib
            gtk3
            SDL2
            stdenv.cc.cc.lib
            zlib
          ];

          # The shader compiler's libraries sit next to the program.
          appendRunpaths = [ "$ORIGIN" ];

          dontConfigure = true;
          dontBuild = true;
          # Mods patch the recompiled functions, so leave the program as released.
          dontStrip = true;
          # Wrapped once, in postFixup.
          dontWrapGApps = true;

          desktopItems = [
            (makeDesktopItem {
              name = "conkerbfdreloaded";
              desktopName = "Conker's Bad Fur Day: Reloaded";
              comment = "Native PC port of Conker's Bad Fur Day";
              exec = "conkerbfdreloaded";
              icon = "conkerbfdreloaded";
              categories = [ "Game" ];
            })
          ];

          installPhase = ''
            runHook preInstall

            app=$out/share/conkerbfdreloaded
            install -Dm755 -t $app ConkerBFDReloaded
            install -Dm644 -t $app libdxcompiler.so libdxil.so
            cp -R assets $app/
            install -Dm644 -t $out/share/licenses/conkerbfdreloaded LICENSE
            install -Dm644 ${./host/icon/conker_icon.png} \
              $out/share/icons/hicolor/1024x1024/apps/conkerbfdreloaded.png

            runHook postInstall
          '';

          # The program finds assets/ through the working directory, and SDL2 and RT64 load
          # Vulkan at run time. zenity is its fallback file picker.
          postFixup = ''
            makeWrapper $out/share/conkerbfdreloaded/ConkerBFDReloaded $out/bin/conkerbfdreloaded \
              "''${gappsWrapperArgs[@]}" \
              --chdir $out/share/conkerbfdreloaded \
              --prefix LD_LIBRARY_PATH : ${lib.makeLibraryPath [ vulkan-loader ]} \
              --suffix PATH : ${lib.makeBinPath [ zenity ]}
          '';

          meta = {
            description = "Native PC port of Conker's Bad Fur Day via static recompilation";
            homepage = "https://github.com/DahSidiAbdallah/ConkerBFDReloaded";
            license = lib.licenses.gpl3Only;
            mainProgram = "conkerbfdreloaded";
            platforms = [ "x86_64-linux" ];
            sourceProvenance = [ lib.sourceTypes.binaryNativeCode ];
          };
        });
    in
    {
      packages = forAllSystems (
        system:
        let
          pkgs = import nixpkgs { inherit system; };
        in
        rec {
          conkerbfdreloaded = pkgs.callPackage package { };
          default = conkerbfdreloaded;
        }
      );

      formatter = forAllSystems (
        system:
        let
          pkgs = import nixpkgs { inherit system; };
        in
        pkgs.nixfmt-tree
      );
    };
}
