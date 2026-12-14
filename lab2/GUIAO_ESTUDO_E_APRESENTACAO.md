# Guião Completo de Estudo, Treino no Lab e Apresentação — RCOM Lab 2

> **Para que serve este ficheiro:** Foi feito para leres do início ao fim assumindo que **não sabes nada de memória**, perceberes tudo de verdade (sem decorar cegamente), treinares amanhã à tarde no laboratório e responderes com confiança a qualquer pergunta do professor na apresentação.

---

## 0. Estado Final do que Foi Entregue (Codex)

Na entrega da Parte 1 (código), ficou tudo limpo e seguro:
- **`download.c`**: ficou exatamente a versão robusta que já tínhamos testado com sucesso (gravação atómica em ficheiro temporário + `rename()`, validação do tamanho do `150`, `RETR` restrito a `125`/`150`, retry automático `RETR /path` em `550`, contadores 64-bit, `gethostbyname()`).
- **`README.md`**: o Codex aplicou apenas os 4 pequenos ajustes de documentação (listou `README.md` no zip, completou as tags de erro, removeu a linha `pub/pub/teste.txt` e adicionou a nota de que `Ctrl+C` pode deixar um ficheiro oculto `.download_tmp_*`).
- **Atenção na Demo**: se o professor te pedir para interromperes o download do ISO com `Ctrl+C`, lembra-te de fazer `rm -f .download_tmp_*` depois, porque o código submetido não tem handler de `SIGINT`.

---

## 1. A Visão Geral em 2 Minutos (O que é o Lab 2?)

O Lab 2 junta **duas coisas** que se ligam no final:
1. **Parte 1 (Aplicação FTP `download.c`)**: um programa em C que faz download de ficheiros a partir de um URL `ftp://...` usando sockets TCP diretamente (sem bibliotecas FTP externas).
2. **Parte 2 (Rede da Bancada)**: construir uma rede real com **3 PCs Linux** (`tuxY2`, `tuxY3`, `tuxY4`), **1 Switch branco** (MikroTik CRS326) e **1 Router preto** (MikroTik RB3011, chamado `RC`), para que o `tuxY3` consiga chegar ao servidor FTP do laboratório (`ftp.netlab.fe.up.pt` = `172.16.1.10`) atravessando tudo.

### Mapa Mental da Topologia Final (Exp. 6 / Demo)

```text
   bridgeY0 (NET0.0/24)                 bridgeY1 (NET1.0/24)            Rede Lab (172.16.1.0/24)
┌─────────────────────────┐       ┌───────────────────────────────┐     ┌──────────────────────┐
│  [tuxY3]                │       │                               │     │                      │
│  if_e1: NET0.1   ───────┼───────┼─► [tuxY4 — Router Linux]      │     │                      │
│  (etherA)               │       │   if_e1: NET0.254 (etherB)    │     │                      │
└─────────────────────────┘       │   if_e2: NET1.253 (etherD) ───┼─────┼─► [RC — Router Preto]│
                                  │                 │             │     │   ETH2: NET1.254     │
                                  │                 ▼ (ramo)      │     │   ETH1: 172.16.1.Y9  │
                                  │             [tuxY2]           │     │   (NAT Masquerade)   │
                                  │             if_e1: NET1.1     │     │          │           │
                                  │             (etherC)          │     │          ▼           │
                                  └───────────────────────────────┘     │  [Servidor FTP]      │
                                                                        │  172.16.1.10         │
                                                                        │  ftp.netlab.fe.up.pt │
                                                                        └──────────────────────┘

   Rede de Gestão (SEPARADA! Interface if_mng = 10.227.20.0/24):
   Todos os tux têm if_mng ligada ao lab (SSH, DNS 10.227.20.3, gateway default 10.227.20.254).
   CUIDADO: O tráfego da Demo para 172.16.1.10 TEM de sair por if_e1, NUNCA por if_mng!
```

**Regra de ouro para nunca te confundires:**
- **`tuxY3`** está isolado na rede `NET0.0/24` (`bridgeY0`). Só vê o `tuxY4`.
- **`tuxY4`** tem **duas** placas de rede (`if_e1` e `if_e2`), por isso serve de **router Linux** entre `NET0` e `NET1`.
- **`tuxY2`** está ligado em derivação à `bridgeY1` (`NET1.0/24`) — o tráfego de `tuxY3` para o servidor FTP **NÃO** passa pelo `tuxY2`!
- **`RC`** (router comercial preto) liga a tua bancada (`NET1.254`) à rede do laboratório (`172.16.1.Y9`) e faz **NAT**, porque os routers do laboratório não sabem o que é `NET0.0/24` nem `NET1.0/24`.

---

## 2. As 6 Experiências Explicadas do Zero

Se perceberes a ideia de cada experiência, respondes a qualquer pergunta teórica na hora.

### Experiência 1 — Rede IP Local e ARP (`tuxY3` ↔ `tuxY4`)
- **O que fizemos:** Ligámos `tuxY3` (`172.16.60.1`) e `tuxY4` (`172.16.60.254`) na mesma rede, apagámos a tabela ARP (`arp -d`) e fizemos `ping`.
- **O que tens de saber:**
  - **IP (Camada 3)** identifica o destino lógico; **MAC (Camada 2)** identifica a placa de rede física no mesmo enlace Ethernet.
  - **ARP (RFC 826)** descobre o MAC a partir do IP:
    1. **ARP Request** sai em **broadcast** (`ff:ff:ff:ff:ff:ff`) porque o `tuxY3` ainda não sabe o MAC do `tuxY4` ("Quem tem `172.16.60.254`? Diga a `172.16.60.1`").
    2. **ARP Reply** volta em **unicast** diretamente para o MAC do `tuxY3`, porque o `tuxY4` já aprendeu o MAC do `tuxY3` no Request.
  - **Ping (ICMP)**: envia *Echo Request* (tipo 8) e recebe *Echo Reply* (tipo 0).
  - **Como o Wireshark/placa sabe qual é o protocolo?**
    - Cabeçalho Ethernet II → campo **EtherType**: `0x0806` = ARP, `0x0800` = IPv4.
    - Cabeçalho IPv4 → campo **Protocol**: `1` = ICMP, `6` = TCP, `17` = UDP.
  - **Tamanho mínimo Ethernet**: **64 bytes com FCS** (os 4 bytes de checksum no fim) = **60 bytes sem FCS** (é por isso que o ARP Reply aparece com 60 B no Wireshark, com *padding* de zeros, enquanto o Request de saída aparece com 42 B antes de a placa acrescentar o padding).
  - **Interface `lo` (`127.0.0.1/8`)**: *loopback* virtual para comunicação dentro da própria máquina sem sair para a rede física.

### Experiência 2 — Duas Bridges no Switch (Domínios de Broadcast)
- **O que fizemos:** Dividimos o Switch branco em **duas bridges independentes**: `bridgeY0` (`tuxY3` + `tuxY4.e1`) e `bridgeY1` (`tuxY2` + `tuxY4.e2` + `RC.e2`), mantendo `tuxY4.e2` desligada (`DOWN`).
- **O que tens de saber:**
  - Uma *bridge* no switch isola tráfego de **Camada 2**. Criar 2 bridges cria **2 domínios de broadcast** separados.
  - **Prova de isolamento L2:** `ping -b 172.16.60.255` no `tuxY3` chega ao `tuxY4` mas **0 pacotes** chegam ao `tuxY2`; inversamente, `ping -b 172.16.61.255` no `tuxY2` gera **0 pacotes** em `tuxY3` e `tuxY4`.
  - **Por que falha o `ping` unicast de `tuxY3` para `tuxY2`?** Porque estão em sub-redes IP diferentes (`172.16.60.0/24` vs `172.16.61.0/24`) e ainda não há router nem rota em `if_e1` entre elas.

### Experiência 3 — Router Linux (`tuxY4`)
- **O que fizemos:** Ligámos `tuxY4.if_e2`, ativámos encaminhamento IPv4 (`ip_forward=1`), abrimos a `iptables` (`FORWARD ACCEPT`) e adicionámos rotas estáticas em `tuxY3` e `tuxY2`.
- **O que tens de saber:**
  - **Porquê `ip_forward=1`?** Por omissão, um PC Linux não reencaminha pacotes de uma placa de rede para outra.
  - **Porquê `iptables -P FORWARD ACCEPT`?** Os tuxes têm Docker instalado (`docker0`), que põe a política de `FORWARD` em `DROP`! Sem isto, o `tuxY4` deita fora todos os pacotes que tenta encaminhar.
  - **Tabela de rotas (`route -n` ou `ip route`):** Flag `U` = rota ativa (*Up*); Flag `G` = precisa de *Gateway* (outro salto); sem `G` (`0.0.0.0`) = rede diretamente ligada.
  - **O que acontece a um pacote quando atravessa um Router (PERGUNTA CLÁSSICA!):**
    - Os **endereços IP mantêm-se IGUAIS fim-a-fim** (`tuxY3` → `tuxY2`).
    - Os **endereços MAC MUDAM em cada salto** (no 1.º salto é `tuxY3 → tuxY4.e1`; no 2.º salto é `tuxY4.e2 → tuxY2`).
    - O **TTL diminui em 1** (`64 → 63`) para evitar loops infinitos.
    - O `tuxY3` faz ARP pelo **seu gateway** (`tuxY4.e1`), **NÃO** pelo IP final (`tuxY2`)!

### Experiência 4 — Router Comercial (`RC`), ICMP Redirect e NAT
- **O que fizemos:** Ligámos o router preto (`RC`) entre `bridgeY1` (`NET1.254`) e a rede do lab (`172.16.1.Y9`), configurámos rotas e testámos **ICMP Redirect** e **NAT**.
- **O que tens de saber sobre ICMP Redirect:**
  - Se disseres ao `tuxY2` para ir para `NET0` através do `RC` (`NET1.254`), o pacote vai `tuxY2 → RC → tuxY4 → tuxY3` (3 saltos, caminho estúpido porque `RC` recebe o pacote em `bridgeY1` e tem de o devolver pela **mesma** `bridgeY1` para o `tuxY4`!).
  - O `RC` deteta isto e envia um **ICMP Redirect (New nexthop: `tuxY4.e2`)** ao `tuxY2`.
  - Com `accept_redirects=0` (em `all` e `if_e1`), o `tuxY2` ignora o aviso e mantém os 3 saltos.
  - Com `accept_redirects=1`, o `tuxY2` aceita o aviso e passa a enviar diretamente para o MAC do `tuxY4.e2` (2 saltos, RTT mais baixo).
- **O que tens de saber sobre NAT (`masquerade`):**
  - **O que faz?** Quando um pacote de `tuxY3` (`NET0.1`) sai pela porta `ETH1` do `RC`, o NAT substitui o **IP de origem** `NET0.1` pelo IP de uplink do `RC` (`172.16.1.Y9`, que a rede do laboratório conhece) e guarda uma entrada na tabela de tradução para devolver a resposta ao `tuxY3`.
  - **O que acontece se desligares o NAT?** Os pedidos saem com origem `NET0.1`. Os routers do laboratório **não têm rota de regresso** para a tua sub-rede privada interna `NET0.0/24`, logo as respostas nunca voltam → **100% perda**.

### Experiência 5 — DNS
- **O que fizemos:** Configurámos `nameserver 10.227.20.3` em `/etc/resolv.conf` e resolvemos `ftp.netlab.fe.up.pt` (`172.16.1.10`), `example.com` e `google.com`.
- **O que tens de saber:**
  - DNS traduz nomes de domínio em IPs usando tipicamente **UDP, porto 53**.
  - Campos principais: **Transaction ID** (emparelha pedido e resposta), **Flags**, **Question** (nome + tipo) e **Answer** (IP + TTL).
  - Tipos de registo: **`A`** (IPv4), **`AAAA`** (IPv6), **`PTR`** (resolução inversa: IP → nome).
  - Nota prática: o servidor DNS `10.227.20.3` está na rede de gestão (`if_mng`).

### Experiência 6 — FTP, TCP e Controlo de Congestão
- **O que fizemos:** Corremos o nosso `./download` em `tuxY3` sobre a rede completa; depois fizemos um download do ISO (~6,5 GB) interrompido aos 12 s e arrancámos um 2.º download em simultâneo no `tuxY2` entre `t ≈ 4 s` e `t ≈ 9 s`.
- **O que tens de saber:**
  - **2 ligações TCP independentes** (quando o 1.º `RETR` tem sucesso):
    1. **Controlo (porto 21)**: comandos em texto (`USER`, `PASS`, `TYPE I`, `PASV`, `RETR`, `QUIT`) e códigos numéricos (`220`, `331`, `230`, `200`, `227`, `150`, `226`, `221`).
    2. **Dados (porto efémero do `PASV`)**: transfere exclusivamente os bytes do ficheiro.
    *(Se o 1.º `RETR` der `550` e o nosso cliente fizer retry com `/`, abre uma 2.ª ligação de dados → 3 ligações TCP no total).*
  - **3 fases do TCP**:
    1. **Estabelecimento**: *3-way handshake* (`SYN` → `SYN, ACK` → `ACK`).
    2. **Transferência**: segmentos de dados (`PSH, ACK`) + confirmações (`ACK`).
    3. **Terminação**: `FIN, ACK` de cada lado + `ACK` final.
  - **ARQ (Fiabilidade)**: `Sequence Number` e `Acknowledgement Number` (ACKs cumulativos: se chegam 6 bytes, `seq 1:7` e `ack 7`). Se um pacote se perde, o recetor envia **3 ACKs duplicados** e o emissor faz **Fast Retransmit** (ou retransmite por *timeout*).
  - **Controlo de Congestão**: o emissor mantém uma janela interna `cwnd` (não vai no cabeçalho TCP; no cabeçalho vai a janela de fluxo `rwnd` / *Window Size*). Quando o `tuxY2` arranca o 2.º download, os dois fluxos competem pelo caminho comum (Servidor FTP ↔ `RC` ↔ `bridgeY1`), pelo que o débito do `tuxY3` cai **~44%** (`522,6 → 292,5 Mbps`) e recupera para `511,3 Mbps` mal o `tuxY2` para.

---

## 3. O Teu Código `download.c` Explicado Passo a Passo

Não precisas de decorar linhas de C — precisas de saber explicar **a arquitetura e as decisões de desenho** se o professor abrir o [download.c](file:///home/vasco/Desktop/RC/RC/lab2/download.c) à tua frente!

### Fluxo Completo do `main()` (8 Passos)

| Passo | Função em `download.c` | O que faz (em português simples) |
| :--- | :--- | :--- |
| **1. Parse do URL** | `parse_url()` | Valida prefixo `ftp://` (RFC 1738). Se não houver `user:pass@`, usa `anonymous` / `anonymous@`. Procura o **último `@`** antes da primeira `/` (para aceitar `@` na password). Suporta `:port` opcional (default `21`). Rejeita `\r`/`\n` (evita injeção de comandos FTP) e rejeita nomes inválidos (`.`, `..`, `/`). Extrai o *basename* para gravar localmente. |
| **2. DNS** | `resolve_host()` | Chama `gethostbyname()` (pedido explicitamente pelo guião) e converte o IP com `inet_ntoa()` (ex.: `ftp.netlab.fe.up.pt → 172.16.1.10`). |
| **3. Socket Controlo** | `connect_tcp()` | Cria socket TCP (`socket(AF_INET, SOCK_STREAM, 0)`), configura **timeouts de 30 s** (`SO_RCVTIMEO` e `SO_SNDTIMEO`) para nunca bloquear para sempre, e faz `connect()` ao porto 21. |
| **4. Greeting + Login** | `read_ftp_reply()`, `send_ftp_cmd()` | Lê `220`, envia `USER <user>\r\n` (aceita `331` ou `230`) e `PASS <pass>\r\n` (aceita `230`). |
| **5. Modo Binário** | `send_ftp_cmd("TYPE I\r\n")` | Muda para modo binário (*Image*, código `200`) para garantir transferência byte-a-byte sem corromper ficheiros binários (ISOs, imagens, zips). |
| **6. Modo Passivo (`PASV`)** | `enter_passive_and_connect()`, `parse_pasv_response()` | Envia `PASV\r\n`, lê `227 ... (h1,h2,h3,h4,p1,p2)`, calcula **`porta = p1 * 256 + p2`**, e abre o **2.º socket TCP (`data_fd`)** para esse IP e porta. |
| **7. Pedido `RETR` (+ Retry)** | `main()` | Envia `RETR <path>\r\n`. Se o servidor devolver `550` e `<path>` não começar por `/` (caso típico do ProFTPD autenticado com `rcom`, onde o URL tem `var/ftp/pipe.txt` mas o servidor quer `/var/ftp/pipe.txt`), fecha o `data_fd`, reabre novo `PASV` e repete com `RETR /<path>`. Só avança se receber **`125` ou `150`**. Extrai também o tamanho anunciado `(X bytes)` com `parse_expected_size()`. |
| **8. Download + Confirmação** | `download_file()` + `rename()` + `QUIT` | Lê `data_fd` em blocos de **64 KB** com contadores **64-bit** (`uint64_t` + `_FILE_OFFSET_BITS 64` para ficheiros > 4 GB), escreve num **ficheiro temporário** (`mkstemp(".download_tmp_XXXXXX")`), verifica se `bytes == expected_size`, fecha `data_fd`, confirma **`226` ou `250`** no canal de controlo, e só aí faz **`rename()` atómico** para o nome final (se falhar ou der `426`, apaga só o temporário e **não destrói** ficheiros locais já existentes!). No fim envia `QUIT`. |

### 3 Detalhes Técnicos do Código que os Professores Adoram Perguntar
1. **Porquê ler respostas FTP byte a byte em `read_ftp_reply()`?**
   - Porque no FTP (RFC 959), um servidor pode mandar respostas **multi-linha**: linhas intermédias têm hífen (`220-Bem-vindo...`) e a última linha tem o mesmo código seguido de **espaço** (`220 Pronto`). Ler byte a byte até ao `\n` da linha final garante que não consumimos por engano bytes de uma resposta seguinte que já esteja no buffer do socket.
2. **Porquê Modo Passivo (`PASV`) em vez de Ativo (`PORT`)?**
   - No modo Ativo, é o servidor que tenta abrir uma ligação TCP para o cliente — isso falha atrás de **NAT/firewalls** (exatamente como no nosso `RC`!). No modo Passivo, **ambas** as ligações (controlo e dados) são iniciadas pelo cliente, atravessando o NAT sem problemas.
3. **Porquê `signal(SIGPIPE, SIG_IGN)`?**
   - Para evitar que o programa morra silenciosamente com `SIGPIPE` se o servidor fechar o socket de repente enquanto fazemos `write()`; assim `write()` devolve `-1` (`EPIPE`) e imprimimos uma mensagem de erro limpa com a fase.

---

## 4. Como Vai Ser a Apresentação & Roteiro de Treino para Amanhã à Tarde

### O que acontece na Demo
1. O professor dá-te **dois novos prefixos IP** para as tuas bridges (ex.: em vez de `172.16.60.0/24` e `172.16.61.0/24`, pode dar `172.16.80.0/24` e `172.16.81.0/24` → chama-lhes **`NET0`** e **`NET1`**).
2. Tens de montar a cablagem, configurar o Switch, os 3 Tuxes e o Router preto (`RC`).
3. Tens de **descarregar o zip que submeteste no Moodle** (leva também o `md5sum` anotado se quiseres), compilar com `make` e executar `./download` em **`tuxY3`** para descarregar um ficheiro de `ftp.netlab.fe.up.pt`.
4. O professor pode pedir para ver no **Wireshark** (em `tuxY3.if_e1`) as 2 ligações TCP, perguntar como provas que está a passar pela bancada (e não por `if_mng`), ou fazer perguntas sobre o código e as experiências.

---

### Roteiro Completo de Treino (Usa amanhã à tarde no Lab — Cronometra para fazeres em < 15 min!)

> **Substitui sempre:** `Y` = número da bancada; `NET0` = 3 primeiros octetos da `bridgeY0` (ex. `172.16.80`); `NET1` = 3 primeiros octetos da `bridgeY1` (ex. `172.16.81`).

#### Passo 1 — Cablagem Física (6 cabos Ethernet + 1 cabo Consola)
No patch panel da bancada:
1. `TUXY3 E1` → Switch branco (porta `etherA` → vai para `bridgeY0`)
2. `TUXY4 E1` → Switch branco (porta `etherB` → vai para `bridgeY0`)
3. `TUXY4 E2` → Switch branco (porta `etherD` → vai para `bridgeY1`)
4. `TUXY2 E1` → Switch branco (porta `etherC` → vai para `bridgeY1`)
5. **Router preto (`RC`) `ETH2`** → Switch branco (porta `etherE` → vai para `bridgeY1`)
6. **Router preto (`RC`) `ETH1`** → tomada da rede do lab (**`PY.24` / porta 24 do patch panel** — *amanhã confirma a etiqueta exata na bancada para o relatório!*)
7. **Consola** (GTKTerm em `tuxY2`, `/dev/ttyS0`, `115200-8-N-1`, user `admin`, password vazia):
   - Primeiro ligada ao **Switch branco** (`SW CONS`).
   - Depois trocas para o **Router preto** (`ROUTER CONS`).

#### Passo 2 — Switch Branco (MikroTik CRS326, via GTKTerm)
Vê as 5 portas com luz verde / ativas (`H` sem `I`) com `/interface bridge port print brief`:
```routeros
/interface bridge add name=bridgeY0
/interface bridge add name=bridgeY1

# Remover as 5 portas da bridge default (substitui etherA..E pelas portas reais!)
/interface bridge port remove [find interface=etherA]
/interface bridge port remove [find interface=etherB]
/interface bridge port remove [find interface=etherC]
/interface bridge port remove [find interface=etherD]
/interface bridge port remove [find interface=etherE]

# bridgeY0: tuxY3.E1 + tuxY4.E1
/interface bridge port add bridge=bridgeY0 interface=etherA
/interface bridge port add bridge=bridgeY0 interface=etherB

# bridgeY1: tuxY2.E1 + tuxY4.E2 + RC.ETH2
/interface bridge port add bridge=bridgeY1 interface=etherC
/interface bridge port add bridge=bridgeY1 interface=etherD
/interface bridge port add bridge=bridgeY1 interface=etherE

/interface bridge port print brief
```

#### Passo 3 — Os 3 Tuxes (SEMPRE com `managed no` para o NetworkManager não apagar os IPs!)

**Em `tuxY3`:**
```bash
sudo nmcli device set if_e1 managed no
sudo nmcli device set if_e2 managed no
sudo ip addr flush dev if_e1
sudo ip addr flush dev if_e2 && sudo ip link set if_e2 down
sudo ip addr add NET0.1/24 dev if_e1
sudo ip link set if_e1 up
sudo ip route replace NET1.0/24 via NET0.254
sudo ip route replace 172.16.1.0/24 via NET0.254
echo "nameserver 10.227.20.3" | sudo tee /etc/resolv.conf
```

**Em `tuxY4` (Router Linux):**
```bash
sudo nmcli device set if_e1 managed no
sudo nmcli device set if_e2 managed no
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
sudo iptables -t nat -F
sudo ip route replace 172.16.1.0/24 via NET1.254
echo "nameserver 10.227.20.3" | sudo tee /etc/resolv.conf
```

**Em `tuxY2`:**
```bash
sudo nmcli device set if_e1 managed no
sudo nmcli device set if_e2 managed no
sudo ip addr flush dev if_e1
sudo ip addr flush dev if_e2 && sudo ip link set if_e2 down
sudo ip addr add NET1.1/24 dev if_e1
sudo ip link set if_e1 up
sudo ip route replace NET0.0/24 via NET1.253
sudo ip route replace 172.16.1.0/24 via NET1.254
echo "nameserver 10.227.20.3" | sudo tee /etc/resolv.conf
```

#### Passo 4 — Router Preto (`RC`, via GTKTerm em `ROUTER CONS`)
**NÃO faças reset ao RC por rotina!** Primeiro inspeciona o que lá está:
```routeros
/interface bridge port remove [find interface=ether2]
/ip address print
/ip route print
/ip firewall nat print
```
Se houver IPs/rotas antigas em `ether1`/`ether2`, remove-as (`/ip address remove <id>`, `/ip route remove <id>`) e configura:
```routeros
/ip address add address=172.16.1.Y9/24 interface=ether1
/ip address add address=NET1.254/24 interface=ether2
/ip route add dst-address=0.0.0.0/0 gateway=172.16.1.254
/ip route add dst-address=NET0.0/24 gateway=NET1.253

# SÓ adiciona masquerade se /ip firewall nat print NÃO mostrar já uma ativa em ether1!
# (Se existir uma desativada com 'X', faz apenas: /ip firewall nat enable 0)
/ip firewall nat add chain=srcnat action=masquerade out-interface=ether1

# Verificar logo no RC:
/ping 172.16.1.254 count=2
/ping 172.16.1.10 count=2
/ping NET0.1 count=2
```
*(Se `/ping 172.16.1.254` falhar no RC, troca a tomada de `ETH1` no patch panel!)*

#### Passo 5 — Verificação à Prova de Bala em `tuxY3` (CRÍTICO!)
```bash
# 1. PROVAR que vai sair pela bancada (if_e1) e NÃO por if_mng!
ip route get 172.16.1.10
# TEM de mostrar: 172.16.1.10 via NET0.254 dev if_e1 src NET0.1

# 2. Ping salto a salto:
ping -c 2 NET0.254          # tuxY4.e1
ping -c 2 NET1.253          # tuxY4.e2
ping -c 2 NET1.1            # tuxY2
ping -c 2 NET1.254          # RC.ether2
ping -c 2 172.16.1.10       # Servidor FTP (tem de dar ttl=62!)

# 3. Confirmar os 3 saltos reais pela bancada:
traceroute -n 172.16.1.10
# Esperado: 1: NET0.254  ->  2: NET1.254  ->  3: 172.16.1.10

# 4. Confirmar DNS:
getent hosts ftp.netlab.fe.up.pt
# TEM de dar: 172.16.1.10 ftp.netlab.fe.up.pt
```
**Se o DNS falhar na hora:**
- **Plano B**: `echo "172.16.1.10 ftp.netlab.fe.up.pt" | sudo tee -a /etc/hosts`
- **Plano C**: `./download ftp://172.16.1.10/pub/teste.txt`

#### Passo 6 — Compilar e Correr `download` em `tuxY3` (+ Wireshark)
```bash
mkdir -p ~/demo && cd ~/demo
# (Descarregar o lab2_download.zip submetido no Moodle para ~/demo)
unzip lab2_download.zip
make
# (Fallback caso um gcc diferente dê warning: make CFLAGS="-Wall -Wextra -O2")

# Abrir Wireshark em if_e1 com filtro: ftp || ftp-data   (ou: tcp)

# 1. Download anónimo:
./download ftp://ftp.netlab.fe.up.pt/pub/teste.txt
cat teste.txt

# 2. Download autenticado (rcom:rcom):
./download ftp://rcom:rcom@ftp.netlab.fe.up.pt/var/ftp/pipe.txt
cat pipe.txt
# Nota: vai mostrar 550 seguido do retry automático RETR /var/ftp/pipe.txt (sabe explicar isto!)
# Se quiseres evitar o 550, também funciona com barra dupla:
# ./download ftp://rcom:rcom@ftp.netlab.fe.up.pt//var/ftp/pipe.txt

# 3. Teste de erro (mostra a fase que falhou):
./download ftp://ftp.netlab.fe.up.pt/pub/nao_existe.txt

# 4. Se testares o ISO e fizeres Ctrl+C:
rm -f .download_tmp_*
```

#### Extras Rápidos para Aproveitares Amanhã no Lab (para o Relatório de dia 23!)
1. Confirma na etiqueta da bancada se a tomada de uplink do `RC` se chama **`PY.12`** ou **`PY.24`**.
2. Mede o tamanho exato de `pipe.txt` em modo anónimo: `./download ftp://ftp.netlab.fe.up.pt/pipe.txt && wc -c pipe.txt` (para confirmar o valor exato no relatório!).

---

## 5. Perguntas Clássicas que o Professor Pode Fazer (com Respostas Curtas)

### A. Sobre o Código (`download.c`) e FTP
1. **Quantas ligações TCP usa o FTP e para quê?**
   > Duas: uma de **controlo** (porto 21) para comandos/respostas em texto, e uma de **dados** (porto efémero negociado no `PASV`) só para transferir os bytes do ficheiro. *(No nosso código, se um `RETR` devolver `550` e ativar o retry com `/`, abre-se uma segunda ligação de dados).*
2. **Qual é a diferença entre modo Ativo e Passivo? Por que usaram Passivo?**
   > No Ativo (`PORT`), o servidor liga-se ao cliente — falha atrás de NAT/firewalls. No Passivo (`PASV`), o cliente inicia ambas as ligações, atravessando o NAT do `RC` sem problemas.
3. **Como calculas a porta na resposta `227`?**
   > A resposta traz `(h1,h2,h3,h4,p1,p2)`. O IP é `h1.h2.h3.h4` e a porta é **`p1 * 256 + p2`** (ex.: `159 * 256 + 203 = 40907`).
4. **Por que envias `TYPE I`?**
   > Para ativar o modo **binário (Image)**, garantindo que os bytes são transferidos exatamente como estão, sem conversões de fim de linha (`\n` ↔ `\r\n`) que corromperiam ficheiros binários.
5. **Como lidas com respostas multi-linha do servidor (ex.: `220-...`)?**
   > `read_ftp_reply()` lê byte a byte linha a linha: ignora linhas `DDD-...` e só termina quando encontra o mesmo código de 3 dígitos seguido de **espaço** (`DDD `), sem consumir bytes de respostas seguintes.
6. **O que acontece se o servidor abortar a transferência a meio (`426`) ou mandar menos bytes do que anunciou no `150`?**
   > O cliente escreve sempre para um ficheiro temporário (`.download_tmp_XXXXXX`), compara os bytes recebidos com o tamanho anunciado no `150`, e só faz `rename()` para o ficheiro final depois de confirmar `226`/`250`. Se falhar, apaga o temporário e preserva qualquer ficheiro local já existente.
7. **O vosso programa suporta ficheiros maiores que 4 GB (como o ISO)?**
   > Sim: compilamos com `_FILE_OFFSET_BITS 64`, usamos contadores `uint64_t` e lemos em streaming por blocos de 64 KB (sem carregar o ficheiro todo para RAM).
8. **Por que apareceu um `550` no download com `rcom:rcom` e depois funcionou?**
   > O URL `ftp://rcom:rcom@.../var/ftp/pipe.txt` tem o caminho relativo `var/ftp/pipe.txt` após a `/` separadora. O ProFTPD autenticado exige caminho absoluto `/var/ftp/pipe.txt`. O nosso cliente deteta o `550`, reabre `PASV` e repete automaticamente com `RETR /var/ftp/pipe.txt`.

### B. Sobre a Rede e Experiências
9. **Como provas que o download está a passar pela tua bancada e não pela rede de gestão (`if_mng`)?**
   > Três provas: (1) `ip route get 172.16.1.10` mostra `via NET0.254 dev if_e1`; (2) `traceroute -n 172.16.1.10` mostra 3 saltos (`tuxY4 → RC → FTP`) e `ping` devolve `ttl=62`; (3) o Wireshark em `if_e1` captura os pacotes FTP/TCP.
10. **O que muda num pacote IP quando passa do `tuxY3` pelo `tuxY4` até ao `tuxY2`?**
    > Os **IPs de origem e destino mantêm-se**; os **MACs mudam em cada salto**; o **TTL decrementa 1** (`64 → 63`) e o checksum IPv4 é recalculado.
11. **Por que precisaste de `iptables -P FORWARD ACCEPT` no `tuxY4`?**
    > Porque o Docker nos tuxes coloca a política default da cadeia `FORWARD` em `DROP`, bloqueando o reencaminhamento mesmo com `ip_forward=1`.
12. **O que é o NAT e o que acontece se o desligares no `RC`?**
    > O *Source NAT (masquerade)* substitui o IP de origem privado (`NET0.1`) pelo IP de uplink do `RC` (`172.16.1.Y9`). Se desligarmos o NAT, os pacotes saem com origem `NET0.1` e os routers do laboratório não têm rota de retorno para `NET0.0/24`, resultando em 100% de perda.
13. **O que é o ICMP Redirect e quando acontece?**
    > Acontece quando um router (`RC`) recebe um pacote numa interface (`bridgeY1`) e tem de o reencaminhar pela **mesma** interface para outro router (`tuxY4`). O `RC` avisa a origem (`tuxY2`) para enviar diretamente ao `tuxY4`, poupando um salto.
14. **Quantos domínios de broadcast tens na bancada e o que os separa?**
    > Dois (`bridgeY0` e `bridgeY1`), separados em Camada 2 pelas duas *bridges* no switch MikroTik e interligados em Camada 3 pelo router Linux `tuxY4`.
15. **No Wireshark, o que me consegues mostrar desta transferência FTP?**
    > Com filtro `ftp || ftp-data` (ou `tcp`): os dois *3-way handshakes* (`SYN`, `SYN-ACK`, `ACK`) — um para o porto 21 e outro para a porta negociada no `227` —, os comandos `USER/PASS/TYPE I/PASV/RETR`, os dados com `seq`/`ack` cumulativos, o `FIN` na ligação de dados, o `226 Transfer complete` e o `QUIT/221`.
16. **Por que é que o débito do `tuxY3` cai quando arranca um 2.º download no `tuxY2`?**
    > Porque ambos os fluxos TCP passam a partilhar o caminho comum entre o servidor FTP e a `bridgeY1` (incluindo o `RC`), levando o controlo de congestão TCP a reduzir a taxa de envio (~44% de queda no `tuxY3`, recuperando mal o `tuxY2` para).

---

## 6. Troubleshooting Rápido (Se Algo Correr Mal Amanhã ou na Demo)

| Problema | Comando de Diagnóstico | Solução |
| :--- | :--- | :--- |
| O IP de `if_e1` desaparece sozinho | `nmcli device status` | `sudo nmcli device set if_e1 managed no` e voltar a pôr o IP |
| `ping` funciona mas Wireshark em `if_e1` está vazio | `ip route get 172.16.1.10` | Falta a rota `sudo ip route replace 172.16.1.0/24 via NET0.254` (estava a sair por `if_mng`!) |
| `tuxY3` pinga `tuxY4` mas não `tuxY2` | No `tuxY4`: `sysctl net.ipv4.ip_forward` e `sudo iptables -L FORWARD` | `sudo sysctl -w net.ipv4.ip_forward=1` e `sudo iptables -P FORWARD ACCEPT && sudo iptables -F FORWARD`; confirmar rota de regresso no `tuxY2` |
| `tuxY3` pinga `RC.e2` mas não `172.16.1.10` | No `RC`: `/ip firewall nat print` e `/ip route print` | Confirmar `masquerade` ativo em `ether1`, rota `NET0.0/24 → NET1.253` e `ether2` fora da bridge do RC |
| `172.16.1.10` responde mas `ftp.netlab.fe.up.pt` não | `getent hosts ftp.netlab.fe.up.pt` | `echo "nameserver 10.227.20.3" \| sudo tee /etc/resolv.conf` (ou Plano B `/etc/hosts`) |
| `make` falha com erro de warning (`-Werror`) | — | `make CFLAGS="-Wall -Wextra -O2"` |
