# PlatformIO extra script: replaces the DFU upload with tools/upload_nano_esp32.py.
# See that file for the reason and the exact flashing steps.

import os

Import("env")  # noqa: F821  (provided by PlatformIO/SCons)

esptool_py = os.path.join(env.PioPlatform().get_package_dir("tool-esptoolpy"), "esptool.py")  # noqa: F821
upload_script = os.path.join(env.subst("$PROJECT_DIR"), "tools", "upload_nano_esp32.py")  # noqa: F821

env.Replace(  # noqa: F821
    UPLOADCMD='"$PYTHONEXE" "%s" --esptool "%s" --port "$UPLOAD_PORT" "$SOURCE"'
    % (upload_script, esptool_py)
)
