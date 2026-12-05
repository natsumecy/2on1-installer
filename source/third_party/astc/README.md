ASTC decoder from [texture2ddecoder](https://github.com/K0lb3/texture2ddecoder) 1.0.6
(src/Texture2DDecoder: astc.cpp, astc.h, color.h, endianness.h, fp16.h), which took it from
Ishotihadus/mikunyan (ext/decoders/native/astc.c). MIT licence: see LICENSE (and the FP16 notice in
fp16.h). Changes for 2on1: astc.cpp built as C (astc.c, the C++ `isfinite` lines removed), fp16.h
carries a small half-to-float function instead of including the FP16 library.
Used to read the two ASTC game card icons of the user's own successor layout archive; the output
equals texture2ddecoder.decode_astc (BGRA).
