# Preparing a CCMath release

Push a tag such as v0.4.0 or run [Prepare release](../.github/workflows/prepare-release.yml) manually and enter the version. The workflow uses the selected commit and sets the version in the archives without editing the checkout. To preview the artifacts without creating a draft, uncheck **Create a draft GitHub release**.

After the checksums and C++17 consumer tests pass, the workflow creates a draft GitHub release and attaches all six archives and SHA256SUMS. GitHub generates the notes from the most recently published release whose tag still exists, including prereleases. The job summary links to the draft. Review and publish it manually.

The [release categories](../.github/release.yml) use pull request labels. T: New Feature, T: Bugfix and T: Performance take priority. For other pull requests the workflow checks the title before using the category assigned from file paths. Unmatched entries appear under Other changes.

Rerunning the workflow adds missing attachments and retries failed uploads that left empty placeholders. It preserves the draft title and notes. It stops if an uploaded file differs, the tag or draft points to a different commit, or the release is already published.

Actions also saves two artifacts for review.

- **Assets** contains the source tarball, SHA256SUMS and separate ZIPs for headers, CMake, Meson, Premake and Bazel. Each ZIP contains the headers, the license and only the files its build tool needs. The headers ZIP includes version.hpp and works with just the include directory on the compiler search path.
- **Registries** contains entries for vcpkg, ConanCenter, conda-forge, Meson WrapDB and the Bazel Central Registry. These stay in Actions for separate submission. All five use the exact tarball attached to the draft. Repacking it changes the checksums.

## Local build

Run these commands from the repository root with a new output directory. Use Python 3.12 or later, Git, CMake 3.18 or later and a C++17 compiler. Verification also needs Bash, Ninja, Meson, Premake 5, Make and Bazel 8.4.0 or later.

~~~sh
python3 -B packaging/release.py v0.4.0 out/release
python3 -B packaging/verify.py out/release
~~~

The outputs are in out/release/assets and out/release/registries. To check the registry entries against the published archive, regenerate them and compare the directories.

~~~sh
python3 -B packaging/prepare.py out/published --version 0.4.0
diff -ru out/release/registries out/published
~~~

Each registry directory mirrors its upstream checkout. For the first submission, apply baseline.patch in vcpkg and releases.patch in WrapDB with git apply. Copy the other files into their matching directories. Preserve existing version history on subsequent submissions. The vcpkg version record depends on the exact contents of the port.
