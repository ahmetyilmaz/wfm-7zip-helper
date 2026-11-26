# Retained archive fixture

`solid.7z` is a real 7-Zip archive generated locally using py7zr (scratch virtual environment `/Users/ahmet/.hermes/cache/scratch/wfm-py7zr`). It contains `first.txt` (`first content` repeated 1000 times) and `second.txt` (`second content` repeated 1000 times) in one solid block.

- Length: 266 bytes
- Signature: `37 7a bc af 27 1c`
- SHA256: `e9b93a0862c36414520e147cb9f1b425c4ea30730b3d922087bef759da6bbcbc`

The fixture is checked in with the tests so normal `make test` needs no Python archive-generation package or network access. Engine tests request one and four decoder threads against the actual 7z handler. Successful extraction/property application is not proof of achieved parallelism.

All test temporary artifacts belong under `TMPDIR=/Users/ahmet/.hermes/cache/scratch` on this host. Fixture bytes are synthetic test text, not third-party archive content.
