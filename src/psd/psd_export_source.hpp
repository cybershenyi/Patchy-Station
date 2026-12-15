#pragma once

#include <string>

namespace patchy {
class Document;
namespace psd {
// Original format for export defaults only. File Info still describes the open file.
std::string export_source_format(const Document& document);
}
}
