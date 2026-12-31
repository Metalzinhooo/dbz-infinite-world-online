// Ultimas etapas: os argumentos do ld.lld e o empacotamento do .nro. C++ puro, para testar no PC tambem.
#pragma once
#include <string>
#include <vector>

// lib: pasta com switch.ld, os crt*.o e as bibliotecas
std::vector<std::string> args_ligar(const std::string &lib, const std::vector<std::string> &objetos, const std::string &elf);
bool fazer_nro(const std::string &elf, const std::string &nacp, const std::string &icone, const std::string &nro, std::string &erro);
