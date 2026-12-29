// The one zlib call the map makes, with the same meaning; done by unzip.cpp.
#pragma once
typedef unsigned long uLong; typedef unsigned long uLongf; typedef unsigned char Bytef;
#define Z_OK 0
#define Z_DATA_ERROR (-3)
#define Z_BUF_ERROR (-5)
int uncompress2(Bytef* out, uLongf* outSize, const Bytef* in, uLong* inSize);
int uncompress(Bytef* out, uLongf* outSize, const Bytef* in, uLong inSize);
uLong compressBound(uLong size); int compress2(Bytef* out, uLongf* outSize, const Bytef* in, uLong inSize, int level);   // declared only: the map never packs anything
