{
  description = "A client library for the Universal Gungi Interface";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-26.05";

  outputs =
    { self, nixpkgs }:
    let
      inherit (nixpkgs) lib;
      systems = [
        "x86_64-linux"
        "aarch64-linux"
        "x86_64-darwin"
        "aarch64-darwin"
      ];
      eachSystem = f: lib.genAttrs systems (system: f nixpkgs.legacyPackages.${system});

      # The library as its users get it.
      library =
        pkgs: stdenv:
        stdenv.mkDerivation {
          pname = "ugi-client";
          version = "0.1.0";
          src = self;
          nativeBuildInputs = [
            pkgs.cmake
            pkgs.ninja
          ];
          # Its headers alone, and only to build.
          buildInputs = [ pkgs.nlohmann_json ];
          cmakeFlags = [ (lib.cmakeBool "UGI_CLIENT_BUILD_TESTS" false) ];
          meta = {
            description = "Client library for the Universal Gungi Interface";
            homepage = "https://github.com/open-gungi/ugi-cpp";
            license = lib.licenses.mit;
          };
        };

      # The same with its tests, and with warnings as errors.
      withTests =
        pkgs: stdenv: flags:
        (library pkgs stdenv).overrideAttrs (old: {
          pname = "ugi-client-tests";
          buildInputs = old.buildInputs ++ [ pkgs.doctest ];
          cmakeFlags = [
            (lib.cmakeBool "CMAKE_COMPILE_WARNING_AS_ERROR" true)
            (lib.cmakeBool "CMAKE_EXPORT_COMPILE_COMMANDS" true)
            # A test installs the library somewhere else, which absolute paths would not allow.
            (lib.cmakeFeature "CMAKE_INSTALL_INCLUDEDIR" "include")
            (lib.cmakeFeature "CMAKE_INSTALL_LIBDIR" "lib")
          ];
          env.CXXFLAGS = flags;
        });

      tested =
        pkgs: stdenv: flags:
        (withTests pkgs stdenv flags).overrideAttrs {
          doCheck = true;
          checkPhase = "ctest --output-on-failure";
        };

      generatorInputs = pkgs: [
        pkgs.clang-tools
        pkgs.jq
        pkgs.quicktype
      ];
    in
    {
      packages = eachSystem (pkgs: {
        default = library pkgs pkgs.stdenv;
      });

      devShells = eachSystem (pkgs: {
        default = pkgs.mkShell {
          inputsFrom = [ (withTests pkgs pkgs.stdenv "") ];
          packages = generatorInputs pkgs;
        };
      });

      apps = eachSystem (pkgs: {
        generate = {
          type = "app";
          meta.description = "Makes generated/ again, in the current directory";
          program = lib.getExe (
            pkgs.writeShellApplication {
              name = "generate";
              runtimeInputs = generatorInputs pkgs;
              text = "bash tools/generate.sh";
            }
          );
        };
      });

      formatter = eachSystem (
        pkgs:
        pkgs.writeShellApplication {
          name = "format";
          runtimeInputs = [
            pkgs.clang-tools
            pkgs.nixfmt
          ];
          text = ''
            nixfmt flake.nix
            find include src tests examples -name '*.[ch]pp' -exec clang-format -i {} +
          '';
        }
      );

      checks = eachSystem (
        pkgs:
        let
          sanitize = kinds: "-fsanitize=${kinds} -fno-sanitize-recover=all -fno-omit-frame-pointer -g";
          run =
            name: inputs: script:
            pkgs.runCommand "ugi-client-${name}" { nativeBuildInputs = inputs; } ''
              cd ${self}
              ${script}
              touch $out
            '';
        in
        {
          build = library pkgs pkgs.stdenv;
          tests = tested pkgs pkgs.stdenv "";
          tests-clang-libcxx = tested pkgs pkgs.llvmPackages.libcxxStdenv "";
          tests-address-sanitizer = tested pkgs pkgs.clangStdenv (sanitize "address,undefined");
          tests-thread-sanitizer = tested pkgs pkgs.clangStdenv (sanitize "thread");

          tidy = (withTests pkgs pkgs.clangStdenv "").overrideAttrs (old: {
            pname = "ugi-client-tidy";
            nativeBuildInputs = old.nativeBuildInputs ++ [ pkgs.clang-tools ];
            buildPhase = ''
              find ../src ../tests ../examples -name '*.cpp' ! -name '*_windows.cpp' ! -path '*/consumer/*' |
                xargs -P $NIX_BUILD_CORES -n 1 clang-tidy -p . --quiet
            '';
            installPhase = "touch $out";
          });
          format = run "format" [ pkgs.clang-tools pkgs.nixfmt pkgs.shellcheck ] ''
            find include src tests examples -name '*.[ch]pp' -exec clang-format --dry-run -Werror {} +
            nixfmt --check flake.nix
            shellcheck tools/generate.sh
          '';
          generated = run "generated" (generatorInputs pkgs) ''
            bash tools/generate.sh $TMPDIR/generated
            diff -r $TMPDIR/generated generated
          '';
          spec = run "spec" [ ] ''
            cd spec
            sha256sum --check SHA256SUMS
          '';
        }
        // lib.optionalAttrs pkgs.stdenv.hostPlatform.isLinux {
          tests-shared = (tested pkgs pkgs.stdenv "").overrideAttrs (old: {
            cmakeFlags = old.cmakeFlags ++ [
              (lib.cmakeBool "BUILD_SHARED_LIBS" true)
              # So that the tests find it where it has been built.
              (lib.cmakeBool "CMAKE_SKIP_BUILD_RPATH" false)
            ];
          });
        }
        # The compiler for Windows is on the binary cache for this system alone.
        // lib.optionalAttrs (pkgs.stdenv.hostPlatform.system == "x86_64-linux") {
          windows-build = withTests pkgs pkgs.pkgsCross.mingwW64.stdenv "";
        }
      );
    };
}
