# Security policy

Report issues against the latest release or the default branch. For older builds, include the exact version and whether the issue also occurs in the latest release.

## Private reports

Use **Security → Report a vulnerability** on the repository when private reporting is available. If this option is missing, open an issue asking the maintainer to enable private reporting. Keep vulnerability details, proof of concept and sensitive data out of public issues and pull requests.

In a private report, include the interface, audio backend, affected version, operating system, impact, prerequisites and a minimal safe reproduction. Describe a workaround if known. Remove usernames, local paths, private files, credentials and unrelated audio or screen contents.

## Handling

The maintainer can reproduce the problem in an isolated profile, agree on a fix and coordinate disclosure through the advisory. Reporters should wait for coordinated disclosure before publishing details.

## Downloads

Use release assets from this repository and compare their SHA-256 digests with the release manifest. A matching checksum detects changed bytes. The unsigned files do not establish publisher identity. Review custom CSS and icon origins before importing them.
