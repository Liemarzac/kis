#!/bin/sh
# Run Script build phase of the game apps (kis macOS, kis iOS): builds data/ with kisBuild for the
# platform being built, then copies the built data into the app bundle in place of the source assets.
# kisBuild is incremental, so an unchanged asset costs a hash. The apps depend on the kisBuild target,
# which Xcode builds for the Mac whatever the app's platform.
set -eu

KISBUILD="${BUILD_DIR}/${CONFIGURATION}/kisBuild"
BUILT_DATA="${TARGET_TEMP_DIR}/kisBuiltData/data"
BUNDLE_DATA="${TARGET_BUILD_DIR}/${UNLOCALIZED_RESOURCES_FOLDER_PATH}/data"

if [ ! -x "${KISBUILD}" ]; then
    echo "error: kisBuild not found at ${KISBUILD}: the app target must depend on the kisBuild target"
    exit 1
fi

"${KISBUILD}" --source "${SRCROOT}/data" --output "${BUILT_DATA}" --platform "${PLATFORM_NAME}"

mkdir -p "${BUNDLE_DATA}"
rsync -a --delete --exclude kisBuilder.manifest "${BUILT_DATA}/" "${BUNDLE_DATA}/"
