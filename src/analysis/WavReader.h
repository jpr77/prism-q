// PRISM Q — Lector WAV mínimo (PCM 16/24 bits, float 32). Usado por herramientas y pruebas;
// el plugin usará los lectores de JUCE para WAV/FLAC/MP3 (Fase 6).
#pragma once

#include <string>
#include <vector>

namespace prism::analysis
{
bool readWav (const std::string& path, std::vector<float>& left, std::vector<float>& right, double& sampleRate);
}
