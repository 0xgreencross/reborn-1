# How to check your download

You don't have to do any of this to install ReBorn-1. It's here for anyone who wants to know that the file they're about to
put on their FM-1 really comes from the code in this repository.

GitHub builds each beta from the code, on its own computers, and signs a record of it. The record says which exact version of
the code went in and which exact file came out. We can't write that record ourselves or change what it says.

Every file has a fingerprint, called its SHA-256. If a single bit of the file changes, the fingerprint is completely different. So the
check is: does your file have the fingerprint that GitHub signed?

## The easy way, in about two minutes

1. Download the `.fwsc` or the `.zip` from the [releases page](https://github.com/0xgreencross/reborn-1/releases).
2. Get your file's fingerprint. Type the command, a space, then drag the file into the window and press Return.
   - **Mac:** open Terminal and use `shasum -a 256`
   - **Windows:** open PowerShell and use `Get-FileHash`
   - **Linux:** use `sha256sum`
3. Compare it with the `sha256:` line beside the same file on the releases page. Capital or small letters don't matter.
4. To see what GitHub signed, open the [list of signed builds](https://github.com/0xgreencross/reborn-1/attestations) and choose the
   one for your beta. It names the files with their fingerprints, the version of the code, and the build's public log.

If the fingerprints differ, don't install the file. Download it again, and if it still differs,
[tell us](https://github.com/0xgreencross/reborn-1/issues).

## The thorough way, with one command

This checks GitHub's signature itself. You need [GitHub's command line tool](https://cli.github.com) and a free GitHub account
(run `gh auth login` once). In the folder with the download:

```sh
gh attestation verify ReBorn-1-beta-17.1.fwsc --repo 0xgreencross/reborn-1 \
  --signer-workflow zvenson/fm1-build/.github/workflows/build.yml
```

It answers "Verification succeeded!" and names the version of the code. The same command works for the `.zip`.

The build itself is done by [fm1-build](https://github.com/zvenson/fm1-build/tree/v1), a short public recipe that several FM-1
firmwares share, so you can read exactly what it does.

## If you installed from the website

The install link from [reborn.greencross.art](https://reborn.greencross.art) writes the same firmware. For BETA 17.1, its fingerprint is
`132b4113f4e04d92d55048809eb611d783f4a58faa357b63d781eb386ef20909`, the same as the `.fwsc` on the releases page.

## Building it yourself

You can also build the file from the code and compare: [open/BUILDING.md](../open/BUILDING.md). With the same tools you get
the same fingerprint for the `.fwsc`.

## What this doesn't tell you

It proves where the file came from. It doesn't prove that the code has no mistakes. ReBorn-1 is a beta, and you install it at your
own risk. The code is all here to read, and [you can go back to M-VAVE's firmware](BACK_TO_FACTORY.md).
