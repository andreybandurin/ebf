#!/usr/bin/env bash
set -euo pipefail

# 1. Verify the script is executed from the project root
if [[ ! -f "CMakeLists.txt" ]]; then
    echo "Error: CMakeLists.txt not found. Please run this script from the project root." >&2
    exit 1
fi

# 2. Check for gcovr availability
if ! command -v gcovr >/dev/null 2>&1; then
    echo "Error: gcovr not found. Please install it (e.g., sudo apt install gcovr)." >&2
    exit 1
fi

ROOT_DIR="$(pwd)"
BUILD_DIR="${ROOT_DIR}/build-coverage"
REPORT_DIR="${BUILD_DIR}/coverage-report"
REPORT_HTML="${REPORT_DIR}/index.html"

# 3. Clean build from scratch in build-coverage directory
echo "=== Cleaning and configuring ${BUILD_DIR} ==="
rm -rf "${BUILD_DIR}"
mkdir -p "${BUILD_DIR}" "${REPORT_DIR}"

cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" \
    -DCMAKE_BUILD_TYPE=Debug \
    -DEBF_ENABLE_COVERAGE=ON \
    -DEBF_BUILD_TESTS=ON

echo "=== Building project ==="
cmake --build "${BUILD_DIR}" -j"$(nproc)"

# 4. Run unit tests
echo "=== Running tests ==="
ctest --test-dir "${BUILD_DIR}" --output-on-failure

# 5. Generate HTML coverage report
echo "=== Generating gcovr coverage report ==="
gcovr -r "${ROOT_DIR}" \
    --merge-mode-functions=merge-use-line-min  \
    --object-directory "${BUILD_DIR}" \
    --exclude "${BUILD_DIR}" \
    --exclude "${ROOT_DIR}/example" \
    --exclude "${ROOT_DIR}/test" \
    --exclude "${ROOT_DIR}/tests" \
    --html-details "${REPORT_HTML}" \
    --print-summary

# 6. Append LOC statistics via cloc if installed
if command -v cloc >/dev/null 2>&1; then
    CLOC_JSON=$(cloc "${ROOT_DIR}/inc" "${ROOT_DIR}/src" \
        --json \
        --include-lang="C,C++,C/C++ Header" \
        --exclude-dir=build,build-coverage,.git,.idea,.vscode,third_party,external)

    python3 - "${REPORT_HTML}" "${CLOC_JSON}" << 'EOF'
import html
import json
import sys

report_path = sys.argv[1]
raw_json = sys.argv[2].strip()

data = json.loads(raw_json)
rows = []

for lang, stats in data.items():
    if lang in ("header", "SUM"):
        continue
    rows.append(
        f"<tr>"
        f"<td>{html.escape(lang)}</td>"
        f"<td style='text-align:right;'>{stats['nFiles']}</td>"
        f"<td style='text-align:right;'>{stats['blank']}</td>"
        f"<td style='text-align:right;'>{stats['comment']}</td>"
        f"<td style='text-align:right;'><strong>{stats['code']}</strong></td>"
        f"</tr>"
    )

if "SUM" in data:
    s = data["SUM"]
    rows.append(
        f"<tr style='font-weight:bold; border-top:2px solid #8c959f; background:#eaeef2;'>"
        f"<td>SUM</td>"
        f"<td style='text-align:right;'>{s['nFiles']}</td>"
        f"<td style='text-align:right;'>{s['blank']}</td>"
        f"<td style='text-align:right;'>{s['comment']}</td>"
        f"<td style='text-align:right;'>{s['code']}</td>"
        f"</tr>"
    )

table_html = "\n".join(rows)

with open(report_path, "r", encoding="utf-8") as f:
    content = f.read()

cloc_block = f"""
<div style="margin: 24px 0; padding: 16px; border: 1px solid #d0d7de; border-radius: 6px; background: #f6f8fa; font-family: sans-serif;">
  <h3 style="margin-top: 0;">Lines of Code (cloc)</h3>
  <table style="border-collapse: collapse; width: 100%; max-width: 600px; font-size: 14px;">
    <thead>
      <tr style="border-bottom: 2px solid #8c959f; text-align: left;">
        <th style="padding: 6px 8px;">Language</th>
        <th style="padding: 6px 8px; text-align: right;">Files</th>
        <th style="padding: 6px 8px; text-align: right;">Blank</th>
        <th style="padding: 6px 8px; text-align: right;">Comment</th>
        <th style="padding: 6px 8px; text-align: right;">Code</th>
      </tr>
    </thead>
    <tbody>
      {table_html}
    </tbody>
  </table>
</div>
"""

if "</body>" in content:
    content = content.replace("</body>", f"{cloc_block}\n</body>", 1)
else:
    content += cloc_block

with open(report_path, "w", encoding="utf-8") as f:
    f.write(content)
EOF
    echo "cloc statistics appended to ${REPORT_HTML}"
else
    echo "Note: cloc not found, skipping LOC statistics."
fi

echo "=== Done! Report saved to: ${REPORT_HTML} ==="

