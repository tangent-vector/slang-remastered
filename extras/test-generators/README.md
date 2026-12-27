# Test generators

This directory has scripts that generate Slang tests. A generated test lives under `tests/generated/`. Do not edit a generated test by hand. The next run of the script overwrites your edit.

## CI check

The workflow `.github/workflows/check-generated-tests.yml` runs on every pull request and in the merge queue. It keeps the generated tests in sync with the scripts.

The workflow does these steps:

1. It runs every script that matches `extras/test-generators/generate-*.py`.
2. It checks that `git status` shows no change under `tests/generated/`.
3. It fails when a generated file is different, missing or new. The log shows the diff.

To get the same result on your machine, run the scripts from the repository root and look at the status:

```bash
for generator in extras/test-generators/generate-*.py; do python3 "$generator"; done
git status -- tests/generated
```

The check fails in two cases:

- You edited a generated file by hand. Make the same change in the script, then run the script again.
- You changed a script and did not commit the new output. Run the script and commit the changed files.

A new script must have a name that matches `generate-*.py`. It must write only below `tests/generated/`. It must not need arguments or other tools than Python 3.
