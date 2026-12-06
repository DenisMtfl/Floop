# Contributing

Please keep project-facing text in English and preserve upstream notices and licenses.

1. Work in a feature branch and make small, reviewable changes.
2. Run `bash scripts/test.sh` from the repository root.
3. For firmware changes, rebuild and verify the artifacts, update the checksum manifest and record relevant size and test results.
4. Describe compatibility and safety implications, including sample-slot replacement, flash erasure and recovery.
5. Include hardware evidence only when there was a real device test; otherwise mark it pending.

Avoid committing raw device dumps, Wi-Fi passwords, personal projects, serial numbers or private sample content. Use the bug report or hardware report issue template. Include exact steps, commit ID, hardware revision, expected and observed behavior, and sanitized logs.
