### LDAC decoder

License: MIT. Copyright (c) 2021 Dirk Helbig. The complete text is in `LICENSE`.
This decoder is based on the MIT-licensed LibAtrac9 reverse-engineering work by
Alex Barney.

this is an early stage, jet functional LDAC audio stream decoder.

Shout-out to [@Thealexbarney](https://github.com/Thealexbarney) for the heavy lifting.
LDAC is basically a stripped down, streaming only ATRAC9.

#### Build
```sh
$ make
```

#### Usage
see ldacdec.c for example usage

#### ldacdec
takes an LDAC stream and decodes it to WAV

#### ldacenc
uses Android LDAC encoder library to create LDAC streams from audio
