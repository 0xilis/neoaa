# Reporting Security Issues

neoaa/LNAA is meant for public use of the `.aar` file format, and is not meant to be an entrypoint for bad actors. I appreciate your efforts to responsibly disclose your findings, and will make every effort to acknowledge your contributions.

To report a security issue with the library code, please use the GitHub Security Advisory ["Report a Vulnerability"](https://github.com/0xilis/libNeoAppleArchive/security/advisories/new) tab on libNeoAppleArchive page.

The CLI code itself is much smaller than the library code, and also much less likely and expected to contain vulnerabilities. Nonetheless, if you do find an issue with the CLI code, please use the GitHub Security Advisory ["Report a Vulnerability"](https://github.com/0xilis/libNeoAppleArchive/security/advisories/new) tab on neoaa page.

I will send a response indicating the next steps in handling your report. After the initial reply to your report, I will keep you informed of the progress towards a fix and full announcement, and may ask for additional information or guidance.

### Previous Reports / Buglist (CLI Code)

- (neoaa internal find) Versions 1.0.0 Beta 4 and below have the `neoaa add` command affected by a unlikely to be exploitable Use After Free. This has been addressed in this commit: Advisory here: [https://github.com/0xilis/neoaa/commit/bd4e5b88d422cdfa323bec9de2288c30938d6a43](https://github.com/0xilis/neoaa/commit/bd4e5b88d422cdfa323bec9de2288c30938d6a43). 