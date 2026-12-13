# Preparing a CCMath release

## Release candidate

1. Run [Prepare release candidate](../.github/workflows/prepare-release-candidate.yml) from main. Enter v0.4.0 and candidate number 1. The project version must already be 0.4.0. The default run builds the packages and previews the comparison without creating branches or tags.
2. If the [release branch rules](https://github.com/Rinzii/ccmath/rules/17645658) restrict branch creation, have an administrator create release/0.4.x at the commit in the preview. Select that branch for the next run. Otherwise the workflow can create the branch from main.
3. Enable **Create branches and tag** to start review. The workflow freezes review-base/v0.3.0 at the previous release and creates the annotated tag v0.4.0-rc.1. The archives use 0.4.0 so reviewers can test the intended release packages.
4. Open the prefilled review PR from the run summary. Check the title and body before submitting it. The base is review-base/v0.3.0 so the diff covers the entire release. Keep this PR open for review only, as in [#149](https://github.com/Rinzii/ccmath/pull/149).
5. Limit changes on release/0.4.x to release fixes. After changes, rerun the candidate workflow from release/0.4.x with the next candidate number. Existing branches and tags stay in place.
6. Check [CI](../.github/workflows/ci.yml) and [CodeQL](../.github/workflows/codeql.yml) on the release branch. Run either workflow manually if the candidate commit has no branch run. The release branch checks are CCMath CI, CCMath release CI, and CCMath CodeQL.
7. After approval, use the separate PR link in the summary to merge any outstanding fixes into main, as in [#207](https://github.com/Rinzii/ccmath/pull/207). Use a merge commit so main contains the approved commit. Keep the release branch.

## Full release

Run [Prepare release](../.github/workflows/prepare-release.yml) from release/0.4.x for v0.4.0 with **Create a draft GitHub release** and **Promote the approved candidate** enabled. The latest candidate must match the branch tip and be in main. Both branch workflows must pass on that commit. The review PR needs an approval on that commit with no outstanding change requests. Only reviews from people who currently have write access count.

Promotion prepares a draft and verifies the uploaded files before creating the public annotated tag v0.4.0. If the run fails, retry it before publishing. Review the notes and attachments, then publish the release. Close the review PR without merging it and delete only review-base/v0.3.0. Submit the registry entries separately.

Pushing an annotated release tag also starts the draft workflow. For releases without a candidate, the workflow still accepts a manual run with promotion disabled. Push the annotated tag at the tested commit before publishing that draft. To preview the artifacts alone, uncheck **Create a draft GitHub release**.

## Release artifacts

After the checksums and C++17 consumer tests pass, the workflow attaches the archives and SHA256SUMS to the draft. The notes start at the highest earlier published version with a vMAJOR.MINOR.PATCH tag. This includes v0.3.0 even though GitHub marked it as a prerelease. Candidate tags do not shorten the changelog.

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
