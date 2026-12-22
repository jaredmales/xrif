# Adapted from mxlib. A docs-only build must not replace an existing report.
if(NOT DEFINED COVERAGE_REPORT_DIR OR COVERAGE_REPORT_DIR STREQUAL "")
    message(FATAL_ERROR "COVERAGE_REPORT_DIR is required")
endif()
if(EXISTS "${COVERAGE_REPORT_DIR}/index.html")
    return()
endif()
file(MAKE_DIRECTORY "${COVERAGE_REPORT_DIR}")
file(WRITE "${COVERAGE_REPORT_DIR}/index.html" "<!doctype html>
<html lang=\"en\">
<head>
  <meta charset=\"utf-8\">
  <meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">
  <title>XRIF coverage report</title>
  <link href=\"../doxygen-awesome.css\" rel=\"stylesheet\">
  <style>
    body {
      font-family: var(--font-family, sans-serif);
      color: var(--page-foreground-color, #2f4153);
      background: var(--page-background-color, #ffffff);
      margin: 2rem;
    }
  </style>
</head>
<body>
  <h1>Coverage report has not been generated.</h1>
  <p>Run <code>cmake --build _build --target coverage</code> from the repository root.</p>
  <p>Use your configured build directory in place of <code>_build</code>.</p>
</body>
</html>
")
