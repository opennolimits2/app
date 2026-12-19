import os
import re
import sys
import zipfile

source_directory, generated_directory, output_directory = sys.argv[1:4]
with open("CMakeLists.txt", encoding="utf-8") as cmake_file:
    version = re.search(r"project\(nl2 VERSION ([0-9.]+)", cmake_file.read()).group(1)
package_path = os.path.join(output_directory, "data" + version.replace(".", "") + ".nlp")
entries = []
for directory, _, names in os.walk(source_directory):
    for name in names:
        if name == ".DS_Store":
            continue
        full_path = os.path.join(directory, name)
        entries.append(("data/" + os.path.relpath(full_path, source_directory).replace(os.sep, "/"), full_path))
if os.path.isdir(generated_directory):
    for name in os.listdir(generated_directory):
        entries.append(("data/" + name, os.path.join(generated_directory, name)))
entries.sort()
with zipfile.ZipFile(package_path, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
    for archive_name, full_path in entries:
        info = zipfile.ZipInfo(archive_name, (2000, 1, 1, 0, 0, 0))
        info.compress_type = zipfile.ZIP_DEFLATED
        info.external_attr = 0o644 << 16
        with open(full_path, "rb") as file:
            archive.writestr(info, file.read())
print(package_path)
