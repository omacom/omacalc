{
  description = "Omacalc: a Qt Quick calculator";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/0a961f2ba865a8881a7689536f72d7a37a9b0c9b";

  outputs =
    { self, nixpkgs }:
    let
      system = "x86_64-linux";
      pkgs = import nixpkgs { inherit system; };
      package = pkgs.stdenv.mkDerivation {
        pname = "omacalc";
        version = "unstable";
        src = pkgs.lib.fileset.toSource {
          root = ./.;
          fileset = pkgs.lib.fileset.unions [
            ./CMakeLists.txt
            ./src
            ./fonts
            ./tests
            ./pkgbuild
            ./LICENSE
          ];
        };
        nativeBuildInputs = [
          pkgs.cmake
          pkgs.ninja
          pkgs.qt6.wrapQtAppsHook
        ];
        buildInputs = [
          pkgs.qt6.qtbase
          pkgs.qt6.qtdeclarative
          pkgs.qt6.qtwayland
        ];
        cmakeBuildType = "Release";
        doCheck = true;
        checkPhase = ''
          runHook preCheck
          export HOME="$TMPDIR/test-home"
          mkdir -p "$HOME"
          QT_QPA_PLATFORM=offscreen ctest --output-on-failure --no-tests=error
          runHook postCheck
        '';
        installPhase = ''
          runHook preInstall
          install -Dm755 omacalc "$out/bin/omacalc"
          install -Dm644 ../pkgbuild/omacalc.desktop "$out/share/applications/omacalc.desktop"
          install -Dm644 ../pkgbuild/omacalc.svg "$out/share/icons/hicolor/scalable/apps/omacalc.svg"
          # Let Qt discover the icon without relying on a system icon theme.
          ln -s ${pkgs.hicolor-icon-theme}/share/icons/hicolor/index.theme "$out/share/icons/hicolor/index.theme"
          install -Dm644 ../LICENSE "$out/share/licenses/omacalc/LICENSE"
          install -Dm644 ../fonts/OFL.txt "$out/share/licenses/omacalc/OFL.txt"
          runHook postInstall
        '';
        meta = {
          description = "Simple Qt Quick calculator";
          homepage = "https://github.com/omacom/omacalc";
          license = pkgs.lib.licenses.mit;
          platforms = [ system ];
          mainProgram = "omacalc";
        };
      };
    in
    {
      packages.${system}.default = package;
      apps.${system}.default = {
        type = "app";
        program = "${package}/bin/omacalc";
        meta.description = "Launch Omacalc";
      };
      devShells.${system}.default = pkgs.mkShell {
        inputsFrom = [ package ];
        packages = [ pkgs.pkg-config ];
        # Unwrapped development binaries need the QML module search path.
        QML_IMPORT_PATH = "${pkgs.qt6.qtdeclarative}/lib/qt-6/qml";
      };
      checks.${system}.default = package;
    };
}
