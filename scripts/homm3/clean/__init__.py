"""homm3.clean - `homm3 clean` - derive a clean source tree from the matching one.

The matching tree carries scaffolding that exists only to prove the source
reproduces retail object code: VA/DC/Mac address claims, DATA/DATA_COMPGEN
delinker metadata, `#if 0 // @carcass` claim carriers, the Classic Mac
reference arms, the clang analysis arms and the dual-build enum machinery.
None of it survives into what the pinned VC6 compiles for retail, so the
generator performs those expansions ahead of time and emits ordinary C++.

  source.py     the generator: lexer passes, rule table, residue checks and
                output guards (`homm3 clean --out DIR`)
  verify.py     `--verify`: compile the generated tree with the pinned VC6
                profiles and compare each object with the matching tree's
  publish.py    `--publish BRANCH`: commit a generated tree onto a generated
                branch (local only)
  build_files.py  the tree's build descriptions (.dsw/.dsp, .sln/.vcxproj,
                CMake) and tools/retail_inputs.py, from one project model
  project/      files the generated tree carries verbatim (its README, the
                top-level CMakeLists.txt and cmake/)

See docs/tooling/clean-source.md.
"""
