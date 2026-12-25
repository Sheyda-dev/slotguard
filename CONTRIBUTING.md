# Contributing
Run `make test sanitize` before opening a pull request. Add a test for every behaviour change.
Keep `src/` free of heap allocation and OS calls. If timing changes, regenerate `make results`.
