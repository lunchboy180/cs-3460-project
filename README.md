# GitHub Project Slitherer

## Selected project topic: GitHub Project Crawler

### Team:
Gregory Steele
* A02331901
* A02331901@aggies.usu.edu

Matthew Harrison
* A02359710
* A02359710@aggies.usu.edu

Jonah Stringfellow (Team Leader)
* A02444988
* a02444988@aggies.usu.edu


## Build instructions
`vcpkg`, `ninja`, and their dependencies need to be installed to build. The Windows
script initializes the Visual Studio C++ build environment automatically.

Linux:  
Run the `build.sh` script  

Windows:  
Run the `build.bat` script  

## Run instructions
Run the binary under `build/Slitherer`

Windows:  
Run the executable in `build-vcpkg/Release`

### Tests

Run the offline test suite with `ctest --test-dir build --output-on-failure`.
To include the optional live GitHub API test, set
`SLITHERER_LIVE_GITHUB_TEST=1` before running the test suite. The live test
searches for the public `octocat/Hello-World` repository and may be affected by
network availability or GitHub rate limits.
