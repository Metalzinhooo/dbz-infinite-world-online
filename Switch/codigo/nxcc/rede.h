// HTTPS pelo servico ssl do proprio Switch, que confere o certificado e o nome do servidor.
#pragma once
#include <atomic>
#include <string>
#include "versao.h"

bool rede_ver(Novidade &n, const std::atomic<bool> &parar);  // sem internet: false, sem erro
bool rede_baixar(const Novidade &n, const std::string &para, std::atomic<int> &pct, const std::atomic<bool> &parar,
                 std::string &erro);
