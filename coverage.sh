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
    --object-directory "${BUILD_DIR}" \
    --exclude "${BUILD_DIR}" \
    --exclude "${ROOT_DIR}/test" \
    --exclude "${ROOT_DIR}/tests" \
    --html-details "${REPORT_HTML}" \
    --print-summary

# 6. Append LOC statistics via cloc if installed
if command -v cloc >/dev/null 2>&1; then
    echo "=== Counting LOC with cloc ==="
    CLOC_OUTPUT=$(cloc "${ROOT_DIR}/inc""${ROOT_DIR}/src" \
        --exclude-dir=build,build-coverage,.git,.idea,.vscode,third_party,external \
        --quiet)

    python3 - "${REPORT_HTML}" "${CLOC_OUTPUT}" << 'EOF'
import html
import sys

report_path = sys.argv[1]
cloc_text = sys.argv[2].strip()

with open(report_path, "r", encoding="utf-8") as f:
    content = f.read()

cloc_block = f"""
<div style="margin: 24px 0; padding: 16px; border: 1px solid #d0d7de; border-radius: 6px; background: #f6f8fa; font-family: monospace;">
  <h3 style="margin-top: 0; font-family: sans-serif;">Lines of Code (cloc)</h3>
  <pre style="margin: 0; overflow-x: auto;">{html.escape(cloc_text)}</pre>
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

