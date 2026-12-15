# Examples

Build and run the unit circle example from the repository root with a C++17 compiler.

```sh
c++ -std=c++17 -Iinclude -Iexamples/common examples/src/unit_circle.cpp -o unit_circle
./unit_circle
```

## Standalone projects

After [setting up the generator](../CONTRIBUTING.md#library-build-files), name one or more examples.

```sh
uv run --locked --no-dev ccmath generate --examples unit_circle hypot_distance
cmake -S out/examples/unit_circle -B out/build-unit-circle
cmake --build out/build-unit-circle
out/build-unit-circle/unit_circle
```

Each project contains its own source, shared headers, and a vendored copy of CCMath. You can move the directory anywhere.
Edit the originals in [src](src/). Regenerating a project replaces its copies.

CMake is the default. Combine --cmake, --msbuild, --meson, --premake, and --bazel, or use --all.
Omit the names to generate a separate project for every example.

```sh
uv run --locked --no-dev ccmath generate --all --examples
```

Open the generated .vcxproj in Visual Studio or use a Developer Command Prompt.

```bat
msbuild out\examples\unit_circle\unit_circle.vcxproj /p:Configuration=Release /p:Platform=x64
```

## Repository targets

```bash
cmake -S . -B out/examples -G Ninja -DCCMATH_BUILD_EXAMPLES=ON -DCCMATH_BUILD_TESTS=OFF
cmake --build out/examples --target ccmath-example-unit_circle
out/examples/examples/ccmath-example-unit_circle
```

Add a .cpp file to [src](src/). A file named unit_circle.cpp becomes the target ccmath-example-unit_circle.
Build the ccmath-example-all target to compile every example.
