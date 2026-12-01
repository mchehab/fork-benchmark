# forks_test

This standalone provider measures launching a shell command through `fork`,
`posix_spawn`, or `vfork`, with a static or dynamic parent executable. Every
iteration runs `/bin/sh`; static cases invoke the bundled, statically linked
`ls-static`, while dynamic cases invoke the system `ls`. The provider reports
completed commands per second in CSB's `key=value;` format.

Build every variant on the machine that will execute it:

```bash
make
```

The CSB integration is documented in
[`doc/bm-external/forks_test.md`](../../doc/bm-external/forks_test.md), with one
config per case under `config/bm-external/forks_test/`.
