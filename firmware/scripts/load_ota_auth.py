Import("env")
import os
import re

secrets_path = os.path.join(env["PROJECT_INCLUDE_DIR"], "secrets.h")
if os.path.isfile(secrets_path):
    with open(secrets_path, "r", encoding="utf-8", errors="ignore") as f:
        match = re.search(r'^\s*#define\s+OTA_PASSWORD\s+"([^"]*)"', f.read(), re.M)
        if match and match.group(1):
            env.Append(UPLOADERFLAGS=["--auth=" + match.group(1)])
