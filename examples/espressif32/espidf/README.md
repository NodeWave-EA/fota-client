# ESP-IDF examples

Each example directory is an independent ESP-IDF project. From an example
directory, select a chip target and build:

```sh
idf.py set-target <chip>
idf.py build
```

Supported targets are `esp32`, `esp32s2`, `esp32s3`, `esp32c3`, `esp32c5`,
and `esp32c6`. The checked-in `sdkconfig.defaults` files do not pin a target;
`idf.py set-target` selects the desired chip for the local build.
