FROM ghcr.io/wiiu-env/devkitppc:20260204

COPY --from=ghcr.io/wiiu-env/wiiumodulesystem:20230719 /artifacts $DEVKITPRO
COPY --from=ghcr.io/wiiu-env/libiopshell:20260219 /artifacts $DEVKITPRO

WORKDIR project
