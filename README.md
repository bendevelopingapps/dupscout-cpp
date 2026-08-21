# DupScout C++

![DupScout icon](assets/icon.svg)

DupScout finds exact duplicate files without deleting anything. It first groups files by size, hashes likely matches in parallel, and then compares their bytes to prevent false matches.

It is useful for photographers, IT teams, and anyone who wants to understand wasted storage before cleaning it.

## Build and run

```bash
make
./build/dupscout ~/Documents --min-size 1024 --json duplicates.json
```

## Safety

DupScout is read-only. It reports duplicate groups and possible savings. It never removes or changes files.

## Test

```bash
make test
```

See [proof/VERIFICATION.md](proof/VERIFICATION.md) for the tested sample scan.

## Tech

C++20, `std::filesystem`, asynchronous hashing, exact byte verification, JSON reporting, Make, and GitHub Actions.

## License

MIT
