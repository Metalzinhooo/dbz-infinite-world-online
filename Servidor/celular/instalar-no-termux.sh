#!/data/data/com.termux/files/usr/bin/bash
# Roda DENTRO do Termux. Deixa o celular como um pequeno servidor:
#  - servicos em runit (termux-services): ligam no boot e voltam sozinhos se cairem;
#  - SSH na porta 8022, so com chave (sem senha);
#  - o servidor de salas do jogo como o primeiro servico.
# Pode rodar de novo a vontade. Espera em $1 a pasta com os .py e o config.json do servidor, servico e chave.pub.
set -eu
SRC=${1:?pasta com os arquivos}
export DEBIAN_FRONTEND=noninteractive
apt-get update -q
apt-get -yq -o Dpkg::Options::=--force-confnew full-upgrade
apt-get -yq -o Dpkg::Options::=--force-confnew install python openssh termux-services
mkdir -p ~/servidores ~/.ssh ~/.termux/boot
install -m 755 "$SRC/servico" "$PREFIX/bin/servico"

# SSH so com chave
chmod 700 ~/.ssh
touch ~/.ssh/authorized_keys
chmod 600 ~/.ssh/authorized_keys
grep -qxF "$(cat "$SRC/chave.pub")" ~/.ssh/authorized_keys || cat "$SRC/chave.pub" >> ~/.ssh/authorized_keys
mkdir -p "$PREFIX/etc/ssh/sshd_config.d"
printf 'PasswordAuthentication no\nKbdInteractiveAuthentication no\nPermitEmptyPasswords no\n' > "$PREFIX/etc/ssh/sshd_config.d/50-servidor.conf"
grep -q 'sshd_config.d' "$PREFIX/etc/ssh/sshd_config" || sed -i "1i Include $PREFIX/etc/ssh/sshd_config.d/*.conf" "$PREFIX/etc/ssh/sshd_config"
"$PREFIX/bin/ssh-keygen" -A
"$PREFIX/bin/sshd" -t

# no boot (Termux:Boot roda tudo desta pasta)
cat > ~/.termux/boot/00-servicos <<'B'
#!/data/data/com.termux/files/usr/bin/sh
termux-wake-lock
. $PREFIX/etc/profile.d/start-services.sh
B
chmod 700 ~/.termux/boot/00-servicos

mkdir -p ~/servidores/salas
for f in admin banco decisao legado lobby loja painel partida ranque rede salas sessao; do
    install -m 644 "$SRC/$f.py" ~/servidores/salas/$f.py
done
# (as regras vem novas; o que se mudou fica em ajustes.json, por cima delas; as contas ficam em ~/servidores/salas/dados)
install -m 644 "$SRC/config.json" ~/servidores/salas/config.json
servico novo salas "python -u salas.py --port 7780"
servico novo sshd "$PREFIX/bin/sshd -D -e" "$HOME"
echo PRONTO
