/* =========================================================================================

   This is an auto-generated file: Any edits you make may be overwritten!

*/

#pragma once

namespace BinaryData
{
    extern const char*   CineWind_Icon_png;
    const int            CineWind_Icon_pngSize = 8265;

    extern const char*   CineWind_logo_png;
    const int            CineWind_logo_pngSize = 8368;

    extern const char*   buy_me_a_cappuccino_2_png;
    const int            buy_me_a_cappuccino_2_pngSize = 4178;

    extern const char*   buy_me_a_cappuccino_png;
    const int            buy_me_a_cappuccino_pngSize = 3023;

    extern const char*   ManropeVariable_ttf;
    const int            ManropeVariable_ttfSize = 164700;

    // Number of elements in the namedResourceList and originalFileNames arrays.
    const int namedResourceListSize = 5;

    // Points to the start of a list of resource names.
    extern const char* namedResourceList[];

    // Points to the start of a list of resource filenames.
    extern const char* originalFilenames[];

    // If you provide the name of one of the binary resource variables above, this function will
    // return the corresponding data and its size (or a null pointer if the name isn't found).
    const char* getNamedResource (const char* resourceNameUTF8, int& dataSizeInBytes);

    // If you provide the name of one of the binary resource variables above, this function will
    // return the corresponding original, non-mangled filename (or a null pointer if the name isn't found).
    const char* getNamedResourceOriginalFilename (const char* resourceNameUTF8);
}
