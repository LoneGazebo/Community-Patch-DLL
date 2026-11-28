# Inputs of the proxy model chain

Fixed data that `proxy/gen/regen_model.py` reads besides the DLL source, kept here so the chain also runs in an export
of this folder (a build without `deps/dll.lock` regenerates the model from the DLL headers beside it). Byte copies;
the originals stay where they were measured, unchanged.

- `boundary-benchmark-results.json`: the boundary benchmark's Lua call counts and timings per scenario, read by
  `classify.py` and `extract_lua.py` (traffic columns). A copy of `research/sources/boundary-benchmark/results.json`.
- `smoke-interface-slots.tsv`: the x64 smoke host's table of the DLL interfaces' methods by vtable slot, read by
  `verify_slots.py` (the runtime cross-check of the clang slots). A copy of
  `tools/x64-dll/evidence/2026-11-10-smoke/run3/interface-slots.tsv`.
