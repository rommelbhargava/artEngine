# Contributing to QRE

Hi there!
We're thrilled that you'd like to contribute to this project.
Your help is essential for keeping this project great and for making it better.

## Code of Conduct

This project and everyone participating in it is governed by the [Code of Conduct](CODE-OF-CONDUCT.md). By participating, you are expected to uphold this code.

## Branching Strategy

Contributors should develop on branches based on `main` and pull requests should be made against `main`.

## Submitting a Pull Request

1. Please read our [code of conduct](CODE-OF-CONDUCT.md) and [license](LICENSE.txt).
1. [Fork](https://github.com/qualcomm/qre/fork) and clone the repository.

    ```bash
    git clone https://github.com/<username>/qre.git
    ```

1. Create a new branch based on `main`:

    ```bash
    git checkout -b <my-branch-name> main
    ```

1. Create an upstream `remote` to make it easier to keep your branches up-to-date:

    ```bash
    git remote add upstream https://github.com/qualcomm/qre.git
    ```

1. Make your changes, add tests, and make sure the tests still pass.
1. Commit your changes using the [DCO](https://developercertificate.org/). You can attest to the DCO by committing with the **-s** or **--signoff** options or manually adding a `Signed-off-by:` trailer:

    ```bash
    git commit -s -m "Really useful commit message"
    ```

1. After committing your changes on the topic branch, sync it with the upstream branch:

    ```bash
    git pull --rebase upstream main
    ```

1. Push to your fork.

    ```bash
    git push -u origin <my-branch-name>
    ```

    The `-u` is shorthand for `--set-upstream`. This will set up the tracking reference so subsequent runs of `git push` or `git pull` can omit the remote and branch.

1. [Submit a pull request](https://github.com/qualcomm/qre/pulls) from your branch to `main`.
1. Pat yourself on the back and wait for your pull request to be reviewed.

Here are a few things you can do that will increase the likelihood of your pull request being accepted:

- Follow the `clang-format` style used in this project. Run `clang-format` on all modified source files before submitting a PR.
- Write tests.
- Keep your change as focused as possible. If you want to make multiple independent changes, please consider submitting them as separate pull requests.
- Write a [good commit message](https://tbaggery.com/2008/04/19/a-note-about-git-commit-messages.html).
- It's a good idea to arrange a discussion with other developers to ensure there is consensus on large features, architecture changes, and other core code changes. PR reviews will go much faster when there are no surprises.

## Coding Standards

- QRE is intended for real-time graphics applications. Performance and minimal memory allocations are critical.
- Ensure cross-platform compatibility (Windows, Linux, and Android).

## Documentation

If you are adding new public APIs, please add Doxygen-friendly comments to the public headers under `include/qre/`.

## Building and Testing Locally

### Prerequisites
- CMake 3.22.1 or newer
- A C++20 compatible compiler (MSVC, Clang, or GCC)

### Build Instructions

```bash
cmake -S . -B build -DQRE_BUILD_UNIT_TESTS=ON
cmake --build build --config Debug
```

### Running Tests

```bash
cd build
ctest --output-on-failure -C Debug
```

## Security Analysis of Pull Requests

To maintain the security and integrity of this project, all pull requests are subject to automated security and compliance checks. If any issues are flagged, contributors are expected to resolve them before the PR can be merged.

By submitting a PR, you agree to participate in this process and help us keep the project secure for everyone.

## Security Issues

If you discover a security vulnerability, please do NOT open a public issue. See our [Security Policy](SECURITY.md) for reporting guidelines.
