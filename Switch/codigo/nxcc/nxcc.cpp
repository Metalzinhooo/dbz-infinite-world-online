// Compilador e ligador que rodam no proprio Switch.
// compilar: argumentos do "clang -cc1"; ligar: argumentos do "ld.lld".
#include "clang/CodeGen/CodeGenAction.h"
#include "clang/Frontend/CompilerInstance.h"
#include "clang/Frontend/CompilerInvocation.h"
#include "clang/Frontend/TextDiagnosticBuffer.h"
#include "llvm/Support/TargetSelect.h"
#include "llvm/Support/VirtualFileSystem.h"
#include "llvm/ADT/Hashing.h"
#include "llvm/Support/raw_ostream.h"
#include "lld/Common/Driver.h"
#include <string>
#include <vector>

LLD_HAS_DRIVER(elf)

// Duas faltas do Switch que o compilador nao aguenta:
//  - o cartao nao da numero a cada arquivo, e o clang usa esse numero para saber se dois arquivos sao o mesmo:
//    aqui o numero sai do caminho;
//  - o mmap de mentira nao poe o zero depois do fim do arquivo: pedir a leitura como "arquivo que muda" faz ler normal.
namespace {
namespace vfs = llvm::vfs;

vfs::Status numerar(const vfs::Status &s, llvm::StringRef caminho) {
  llvm::sys::fs::UniqueID id(s.getUniqueID().getDevice(), (uint64_t)llvm::hash_value(caminho));
  return vfs::Status(s.getName(), id, s.getLastModificationTime(), s.getUser(), s.getGroup(), s.getSize(), s.getType(),
                     s.getPermissions());
}

struct Arquivo : vfs::File {
  std::unique_ptr<vfs::File> f;
  std::string caminho;
  Arquivo(std::unique_ptr<vfs::File> f, std::string c) : f(std::move(f)), caminho(std::move(c)) {}
  llvm::ErrorOr<vfs::Status> status() override {
    auto s = f->status();
    if (!s) return s;
    return numerar(*s, caminho);
  }
  llvm::ErrorOr<std::string> getName() override { return f->getName(); }
  llvm::ErrorOr<std::unique_ptr<llvm::MemoryBuffer>> getBuffer(const llvm::Twine &nome, int64_t tam, bool zero, bool) override {
    return f->getBuffer(nome, tam, zero, /*IsVolatile=*/true);
  }
  std::error_code close() override { return f->close(); }
};

struct Cartao : llvm::RTTIExtends<Cartao, vfs::ProxyFileSystem> {
  static char ID;
  Cartao() : llvm::RTTIExtends<Cartao, vfs::ProxyFileSystem>(vfs::getRealFileSystem()) {}
  llvm::ErrorOr<vfs::Status> status(const llvm::Twine &p) override {
    auto s = vfs::ProxyFileSystem::status(p);
    if (!s) return s;
    return numerar(*s, p.str());
  }
  llvm::ErrorOr<std::unique_ptr<vfs::File>> openFileForRead(const llvm::Twine &p) override {
    auto f = vfs::ProxyFileSystem::openFileForRead(p);
    if (!f) return f;
    return std::unique_ptr<vfs::File>(new Arquivo(std::move(*f), p.str()));
  }
};
char Cartao::ID = 0;
}

void nxcc_iniciar() {
  LLVMInitializeAArch64TargetInfo();
  LLVMInitializeAArch64Target();
  LLVMInitializeAArch64TargetMC();
  LLVMInitializeAArch64AsmPrinter();
  LLVMInitializeAArch64AsmParser();
}

bool nxcc_compilar(const std::vector<const char *> &args, std::string &erros) {
  using namespace clang;
  llvm::IntrusiveRefCntPtr<DiagnosticIDs> ids(new DiagnosticIDs());
  llvm::IntrusiveRefCntPtr<DiagnosticOptions> opts(new DiagnosticOptions());
  auto *buf = new TextDiagnosticBuffer();
  DiagnosticsEngine diags(ids, opts, buf);
  auto inv = std::make_shared<CompilerInvocation>();
  bool ok = CompilerInvocation::CreateFromArgs(*inv, args, diags);
  CompilerInstance ci;
  ci.setInvocation(inv);
  llvm::IntrusiveRefCntPtr<llvm::vfs::FileSystem> cartao(new Cartao());
  ci.createDiagnostics(*cartao, buf, false);
  ci.createFileManager(cartao);
  if (ok) {
    EmitObjAction acao;
    ok = ci.ExecuteAction(acao);
  }
  for (auto it = buf->err_begin(); it != buf->err_end(); ++it)
    erros += it->second + "\n";
  return ok;
}

bool nxcc_ligar(const std::vector<const char *> &args, std::string &erros) {
  std::vector<const char *> a = {"ld.lld"};
  a.insert(a.end(), args.begin(), args.end());
  llvm::raw_string_ostream saida(erros);
  lld::Result r = lld::lldMain(a, saida, saida, {{lld::Gnu, &lld::elf::link}});
  return r.retCode == 0;
}
