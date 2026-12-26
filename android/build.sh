#!/usr/bin/env bash
set -euo pipefail

ANDROID_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${ANDROID_DIR}/.." && pwd)"

# aapt2 only applies --version-name/--version-code when the manifest does not set them itself.
DEFAULT_VERSION="$(sed -nE 's/^set\(TAILREMOTE_VERSION "([0-9.]+)".*/\1/p' "${REPO_ROOT}/windows/CMakeLists.txt")"
VERSION_NAME="${1:-${DEFAULT_VERSION}}"
VERSION_CODE="${2:-1}"
SDK="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-}}"

if [[ -z "${SDK}" || ! -d "${SDK}" ]]; then
  echo "Error: ANDROID_HOME is not set or does not exist." >&2
  exit 1
fi

BUILD_TOOLS="$(ls -d "${SDK}/build-tools/"* | sort -V | tail -n 1)"
ANDROID_JAR="$(ls -d "${SDK}/platforms/android-"* | grep -E 'android-[0-9]+$' | sort -V | tail -n 1)/android.jar"

# The newest NDK and the CMake of the SDK, or the ones already on the PATH.
NDK="${ANDROID_NDK_HOME:-$(ls -d "${SDK}/ndk/"* 2>/dev/null | sort -V | tail -n 1 || true)}"
if [[ -z "${NDK}" || ! -f "${NDK}/build/cmake/android.toolchain.cmake" ]]; then
  echo "Error: No Android NDK found. Install one with: sdkmanager 'ndk;28.2.13676358'" >&2
  exit 1
fi
CMAKE_BIN="$(ls -d "${SDK}/cmake/"*/bin 2>/dev/null | sort -V | tail -n 1 || true)"
export PATH="${CMAKE_BIN:+${CMAKE_BIN}:}${PATH}"

BUILD_DIR="${ANDROID_DIR}/build"
# Kept between builds, because only few changes touch the native code.
NATIVE_DIR="${ANDROID_DIR}/.native"
DIST_DIR="${ANDROID_DIR}/dist"
rm -rf "${BUILD_DIR}"
mkdir -p "${BUILD_DIR}/gen" "${BUILD_DIR}/classes" "${BUILD_DIR}/dex" "${BUILD_DIR}/assets/viewer" "${DIST_DIR}"

cp "${REPO_ROOT}/web/icon.svg" "${ANDROID_DIR}/assets/icon.svg"
# "Share this screen" hands the viewer page to the device that watches.
cp -R "${REPO_ROOT}/web/." "${BUILD_DIR}/assets/viewer/"

for abi in arm64-v8a armeabi-v7a x86_64; do
  cmake -S "${ANDROID_DIR}/native" -B "${NATIVE_DIR}/${abi}" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="${NDK}/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI="${abi}" -DANDROID_PLATFORM=android-26 -DCMAKE_BUILD_TYPE=Release
  cmake --build "${NATIVE_DIR}/${abi}"
  mkdir -p "${BUILD_DIR}/dex/lib/${abi}"
  cp "${NATIVE_DIR}/${abi}/libtailremote.so" "${BUILD_DIR}/dex/lib/${abi}/"
done

"${BUILD_TOOLS}/aapt2" compile --dir "${ANDROID_DIR}/res" -o "${BUILD_DIR}/res.zip"
"${BUILD_TOOLS}/aapt2" link \
  -o "${BUILD_DIR}/unsigned.apk" \
  -I "${ANDROID_JAR}" \
  --manifest "${ANDROID_DIR}/AndroidManifest.xml" \
  -A "${ANDROID_DIR}/assets" \
  -A "${BUILD_DIR}/assets" \
  --java "${BUILD_DIR}/gen" \
  --version-name "${VERSION_NAME}" \
  --version-code "${VERSION_CODE}" \
  --auto-add-overlay \
  "${BUILD_DIR}/res.zip"

find "${ANDROID_DIR}/src" "${BUILD_DIR}/gen" -name "*.java" > "${BUILD_DIR}/sources.txt"
javac --release 11 -classpath "${ANDROID_JAR}" -d "${BUILD_DIR}/classes" @"${BUILD_DIR}/sources.txt"

mapfile -t CLASS_FILES < <(find "${BUILD_DIR}/classes" -name "*.class")
"${BUILD_TOOLS}/d8" --min-api 26 --lib "${ANDROID_JAR}" --output "${BUILD_DIR}/dex" "${CLASS_FILES[@]}"

(cd "${BUILD_DIR}/dex" && zip -q -r -u "${BUILD_DIR}/unsigned.apk" classes.dex lib)
"${BUILD_TOOLS}/zipalign" -f -p 4 "${BUILD_DIR}/unsigned.apk" "${BUILD_DIR}/aligned.apk"

KS_PATH="${ANDROID_KEYSTORE_PATH:-}"
KS_PASS="${ANDROID_KEYSTORE_PASS:-}"
KEY_ALIAS="${ANDROID_KEY_ALIAS:-}"
KEY_PASS="${ANDROID_KEY_PASS:-}"

if [[ -z "${KS_PATH}" ]]; then
  mkdir -p "${ANDROID_DIR}/.keystore"
  KS_PATH="${ANDROID_DIR}/.keystore/local.jks"
  KS_PASS="tailremote-local"
  KEY_ALIAS="tailremote"
  KEY_PASS="tailremote-local"
  if [[ ! -f "${KS_PATH}" ]]; then
    keytool -genkeypair -v -keystore "${KS_PATH}" -storepass "${KS_PASS}" \
      -alias "${KEY_ALIAS}" -keypass "${KEY_PASS}" \
      -keyalg RSA -keysize 2048 -validity 10000 \
      -dname "CN=TailRemote,O=TailRemote,C=US"
  fi
fi

FINAL_APK="${DIST_DIR}/TailRemote-android.apk"
"${BUILD_TOOLS}/apksigner" sign \
  --ks "${KS_PATH}" \
  --ks-pass "pass:${KS_PASS}" \
  --ks-key-alias "${KEY_ALIAS}" \
  --key-pass "pass:${KEY_PASS}" \
  --out "${FINAL_APK}" \
  "${BUILD_DIR}/aligned.apk"

"${BUILD_TOOLS}/apksigner" verify --verbose "${FINAL_APK}"

BADGING="$("${BUILD_TOOLS}/aapt2" dump badging "${FINAL_APK}")"
if [[ "${BADGING}" != *"versionCode='${VERSION_CODE}' versionName='${VERSION_NAME}'"* ]]; then
  echo "Error: APK does not report version ${VERSION_NAME} (${VERSION_CODE})." >&2
  exit 1
fi
echo "OK: Built ${FINAL_APK}"
