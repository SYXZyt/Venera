#include "File.h"
#include <venera/Helpers.h>

Venera::File::File(std::string_view name, std::string_view contents) :
    mName(name),
    mContents(contents)
{
    mContents = std::move(Replace(mContents, "\t", "    "));
    mContents = std::move(Replace(mContents, "\r", ""));
    mLines = Split(mContents, '\n');
}