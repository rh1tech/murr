# A build directory keeps the defaults it was configured with

**Symptom.** A release image behaves like an old one in one respect after a changed default: the Z0's images hosted USB on the native socket only, three releases after its default became both sockets.

**Cause.** A default set with `set(... CACHE ...)` (or an option) is written once, when the directory is first configured. A changed default never reaches an existing directory; build scripts that reuse `build/<board>-...` keep the old value for good, and nothing says so.

**Fix.** Release builds start from empty directories (frank-amiga's `build.sh`: `CLEAN=1`). When a default changes, delete the build directories that took it. Check the value in the release directory's `CMakeCache.txt`, not in CMakeLists.txt.

**Found in:** frank-amiga 2.00-2.02 (`FRANK_USB_HOST`, Z0).
