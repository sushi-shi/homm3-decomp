# Vendor dependencies

The game's translation units under `src/` include these third-party SDK
headers, so the RMG data extraction parses them too. Each directory keeps only
the headers that extraction opens, under `include/`, with its `README.md`
(version and provenance) and its `*.patch` (the proven changes from the public
SDK header). The unmodified public `orig/` header sets, the remaining SDK
headers and the retail zlib source are on `decomp-complete-4.0`.
