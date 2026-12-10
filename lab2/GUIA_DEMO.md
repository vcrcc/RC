# Guia Rápido da Demonstração — RCOM Lab 2 (Semana 14–18 Dez)

> **O que o professor vai pedir na Demo**:
> 1. Replicar a topologia completa da **Parte 2 / Exp. 6** usando **novos endereços IP para as duas bridges** (anunciados na hora — chamamos aqui `NET0` à sub-rede de `bridgeY0` e `NET1` à sub-rede de `bridgeY1`, por ex. `172.16.X0` e `172.16.X1`).
> 2. Compilar e correr o cliente FTP [download.c](file:///home/vasco/Desktop/RC/RC/lab2/download.c) em **`tuxY3`** para descarregar um ficheiro de `ftp.netlab.fe.up.pt` (`172.16.1.10`) atravessando toda a rede (`tuxY3 → tuxY4 → RC (NAT) → Servidor FTP`), provando o tráfego no Wireshark.

---

## Passo 1 — Cablagem Física (5 cabos Ethernet + 1 cabo Consola)

No patch panel da bancada (`Y` = número da bancada):
1. **`TUXY3 E1`** → porta livre do **Switch branco** (vai para `bridgeY0`)
2. **`TUXY4 E1`** → porta livre do **Switch branco** (vai para `bridgeY0`)
3. **`TUXY4 E2`** → porta livre do **Switch branco** (vai para `bridgeY1`)
4. **`TUXY2 E1`** → porta livre do **Switch branco** (vai para `bridgeY1`)
5. **Router preto (RC)**:
   - `ETH1` (uplink) → porta da rede do lab **`PY.12`** (ou porta 24 do patch panel)
   - `ETH2` → porta livre do **Switch branco** (vai para `bridgeY1`)
6. **Cabo de Consola** (GTKTerm `/dev/ttyS0`, `115200-8-N-1`, user `admin`, password em branco):
   - Primeiro ligado ao **Switch branco** (`TUXY2 S0 → CROSS PC` e `CROSS CONS → CONSOLE` do Switch, ou `SW CONS`).
   - Depois de configurar o Switch, troca a ponta da consola para **`ROUTER CONS`** (porta 1 do patch panel) para configurar o **Router preto (RC)**.

---

## Passo 2 — Configurar o Switch MikroTik (via GTKTerm)

*(Opcional se tiver lixo de outra turma: `/system reset-configuration` → `y` → Enter e aguardar 30 s.)*

Anota as portas ativas (`H` sem `I`) com `/interface bridge port print brief` (ou vê as luzes verdes no switch) e agrupa-as:

```routeros
/interface bridge add name=bridge0
/interface bridge add name=bridge1

# Remover as 5 portas usadas da bridge default (substitui os números pelas portas onde ligaste!)
/interface bridge port remove [find interface=etherA]
/interface bridge port remove [find interface=etherB]
/interface bridge port remove [find interface=etherC]
/interface bridge port remove [find interface=etherD]
/interface bridge port remove [find interface=etherE]

# bridge0: tuxY3.E1 (etherA) + tuxY4.E1 (etherB)
/interface bridge port add bridge=bridge0 interface=etherA
/interface bridge port add bridge=bridge0 interface=etherB

# bridge1: tuxY2.E1 (etherC) + tuxY4.E2 (etherD) + RC.ETH2 (etherE)
/interface bridge port add bridge=bridge1 interface=etherC
/interface bridge port add bridge=bridge1 interface=etherD
/interface bridge port add bridge=bridge1 interface=etherE

# Confirmar
/interface bridge port print brief
```

---

## Passo 3 — Configurar os 3 Tuxes (substitui `NET0` e `NET1` pelos prefixos dados na Demo!)

> Exemplo: se o professor der `172.16.80.0/24` e `172.16.81.0/24`, então `NET0=172.16.80` e `NET1=172.16.81`.
> **NUNCA esquecer** `nmcli device set ... manage no` — senão o NetworkManager apaga os IPs passados segundos!

### Em `tuxY3`:
```bash
sudo nmcli device set if_e1 manage no
sudo ip addr flush dev if_e1
sudo ip addr add NET0.1/24 dev if_e1
sudo ip link set if_e1 up
sudo ip route replace NET1.0/24 via NET0.254
sudo ip route replace 172.16.1.0/24 via NET0.254
echo "nameserver 10.227.20.3" | sudo tee /etc/resolv.conf
```

### Em `tuxY4` (Router Linux):
```bash
sudo nmcli device set if_e1 manage no
sudo nmcli device set if_e2 manage no
sudo ip addr flush dev if_e1
sudo ip addr flush dev if_e2
sudo ip addr add NET0.254/24 dev if_e1
sudo ip addr add NET1.253/24 dev if_e2
sudo ip link set if_e1 up
sudo ip link set if_e2 up
sudo sysctl -w net.ipv4.ip_forward=1
sudo sysctl -w net.ipv4.icmp_echo_ignore_broadcasts=0
sudo iptables -P FORWARD ACCEPT
sudo iptables -F FORWARD
sudo ip route replace 172.16.1.0/24 via NET1.254
echo "nameserver 10.227.20.3" | sudo tee /etc/resolv.conf
```

### Em `tuxY2`:
```bash
sudo nmcli device set if_e1 manage no
sudo ip addr flush dev if_e1
sudo ip addr add NET1.1/24 dev if_e1
sudo ip link set if_e1 up
sudo ip route replace NET0.0/24 via NET1.253
sudo ip route replace 172.16.1.0/24 via NET1.254
echo "nameserver 10.227.20.3" | sudo tee /etc/resolv.conf
```

---

## Passo 4 — Configurar o Router MikroTik Preto (`RC`, via GTKTerm na porta `ROUTER CONS`)

*(Se tiver IPs/rotas antigas em `ether1`/`ether2`, vê com `/ip address print` e `/ip route print` e apaga com `remove <id>` antes de adicionar os novos!)*

```routeros
# Endereços das interfaces (Y = número da tua bancada para .Y9, ex. 172.16.1.69/24)
/ip address add address=172.16.1.Y9/24 interface=ether1
/ip address add address=NET1.254/24 interface=ether2

# Rotas (default para rede do lab + estática para NET0 via tuxY4.if_e2)
/ip route add dst-address=0.0.0.0/0 gateway=172.16.1.254
/ip route add dst-address=NET0.0/24 gateway=NET1.253

# Garantir NAT ativo em ether1 (verifica antes com /ip firewall nat print!)
/ip firewall nat add chain=srcnat action=masquerade out-interface=ether1
```

---

## Passo 5 — Verificação Rápida de Conectividade (em `tuxY3`, 15 segundos)

Testa por ordem (se algum falhar, sabes logo exatamente onde está o erro!):
```bash
ping -c 2 NET0.254               # 1. tuxY4.e1 (bridge0)
ping -c 2 NET1.253               # 2. tuxY4.e2 (router Linux)
ping -c 2 NET1.1                 # 3. tuxY2 (bridge1 + ip_forward + iptables)
ping -c 2 NET1.254               # 4. RC.ether2 (rota estática no RC)
ping -c 2 172.16.1.10            # 5. Servidor FTP (NAT no RC!)
ping -c 2 ftp.netlab.fe.up.pt    # 6. DNS (/etc/resolv.conf = 10.227.20.3)
```

---

## Passo 6 — Compilar e Demonstrar o Cliente FTP em `tuxY3`

```bash
unzip lab2_download.zip
make
# (Opcional: abrir Wireshark em if_e1 com filtro "tcp" para identificar os dois fluxos: controlo na porta 21 + dados na porta PASV)

# Modo anónimo:
./download ftp://ftp.netlab.fe.up.pt/pub/teste.txt
cat teste.txt

./download ftp://ftp.netlab.fe.up.pt/pipe.txt
cat pipe.txt

# Modo autenticado (rcom:rcom):
./download ftp://rcom:rcom@ftp.netlab.fe.up.pt/var/ftp/pipe.txt
cat pipe.txt

# Teste de erro (mostra fase que falhou):
./download ftp://ftp.netlab.fe.up.pt/pub/nao_existe.txt
```

---

## Troubleshooting Rápido (se algo falhar na Demo)

| Sintoma | Causa mais comum | Correção rápida |
| :--- | :--- | :--- |
| IP desaparece ao fim de 5 s | `NetworkManager` ativo | `sudo nmcli device set if_e1 manage no` (e `if_e2`) |
| `tuxY3` não pinga `tuxY2` | `ip_forward=0` ou `iptables` | No `tuxY4`: `sysctl -w net.ipv4.ip_forward=1` e `iptables -P FORWARD ACCEPT && iptables -F FORWARD` |
| `tuxY3` pinga `RC.e2` mas não `172.16.1.10` | NAT desativado ou `out-interface` errada | No `RC`: `/ip firewall nat print` e confirmar `masquerade` ativo em `ether1` / `WAN` |
| `tuxY3` pinga `172.16.1.10` mas não `ftp.netlab.fe.up.pt` | DNS não configurado | `echo "nameserver 10.227.20.3" \| sudo tee /etc/resolv.conf` |
| `ether2` do RC não responde | `ether2` ainda está na `bridge` do RC | No `RC`: `/interface bridge port remove [find interface=ether2]` |
