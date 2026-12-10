// PRISM Q — Lector del formato de tensores .pqnn (exportado por tools/model/export_mtt_vgg.py).
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace prism::analysis
{
struct Tensor
{
    std::vector<uint32_t> dims;
    std::vector<float> data;
    size_t size() const noexcept { return data.size(); }
};

class PqnnFile
{
public:
    /** Devuelve false si los datos no son un .pqnn válido. */
    bool parse (const void* data, size_t size);

    const Tensor* find (const std::string& name) const;
    const std::vector<std::string>& getLabels() const noexcept { return labels; }
    const std::map<std::string, Tensor>& all() const noexcept { return tensors; }

private:
    std::map<std::string, Tensor> tensors;
    std::vector<std::string> labels;
};

/** Lee un archivo completo a memoria (solo para pruebas y herramientas). */
std::vector<uint8_t> readFileBytes (const std::string& path);

} // namespace prism::analysis
