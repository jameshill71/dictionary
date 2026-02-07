
# dictionary (C CLI)

A command-line dictionary lookup tool powered by dictionaryapi.dev. Prints the top definition by default, with options for full output or raw JSON for scripting.

## Features
- HTTPS requests via libcurl
- JSON parsing via json-c
- Robust handling of “not found” responses (API returns an object instead of an array)
- URL-encoded queries (supports spaces/special characters)
- `-a/--all` prints all meanings + definitions
- `-j/--json` prints raw JSON (pipe-friendly)

## Requirements (Ubuntu)
```bash
sudo apt update
sudo apt install -y build-essential pkg-config libcurl4-openssl-dev libjson-c-dev
Build
make
Or manually:

gcc -O2 -Wall -Wextra -pedantic dictionary.c -o dictionary -lcurl -ljson-c
Usage
Top definition:

./dictionary hello
All definitions:

./dictionary -a hello
./dictionary --all "ice cream"
Raw JSON (scripting):

./dictionary -j hello
./dictionary --json hello | jq
Help:

./dictionary -h
./dictionary --help
Install / Uninstall
sudo make install
Then run from anywhere:

dictionary -a hello
Uninstall:

sudo make uninstall
Notes
If --all appears to do nothing, ensure the option comes before the word:

dictionary --all hello
(Some shells/environments stop parsing options after the first non-option argument.)
```
---

## License

MIT License

---

## Author

James Hill
Software Engineer (Backend / Systems / Tools)