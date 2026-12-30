# fbalpha2012_neogeo, faster loading and saved states that do not crash

`static/build/RetroArch/.retroarch/cores/fbalpha2012_neogeo_libretro.so` is
libretro/fbalpha2012_neogeo at e092097 with these patches (1 to 3 by
robcodedev, 4 from an idea of robcodedev, 5 for the saved states), built with
the RedOnion toolchain:

    git clone https://github.com/libretro/fbalpha2012_neogeo
    cd fbalpha2012_neogeo && git checkout e092097 && git am ../*.patch
    make -f makefile.libretro platform=classic_armv7_a7 \
        CC=${CROSS_COMPILE}gcc CXX=${CROSS_COMPILE}g++ AR=${CROSS_COMPILE}ar
    ${CROSS_COMPILE}strip -s fbalpha2012_neogeo_libretro.so
