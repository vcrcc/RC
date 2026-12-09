# RCOM — Lab 2 (Parte 2): Registo das Experiências 1 a 6 (Bancada 6)

> **Data da recolha**: 9 de dezembro de 2026 (Laboratório I322, FEUP)  
> **Bancada**: `Y = 6` (`172.16.60.0/24` e `172.16.61.0/24`)  
> **Capturas originais (`.pcapng`) e snapshot de sistema (`system_info.txt`)**: [captures/](file:///home/vasco/Desktop/RC/RC/lab2/experimentos/captures)  
> **Screenshots / Gráficos (`.png`)**: [screenshots/](file:///home/vasco/Desktop/RC/RC/lab2/experimentos/screenshots)

---

## Mapa de Endereçamento e Ligações Físicas (Bancada 6)

| Equipamento | Interface | Endereço IP / Máscara | Endereço MAC Real | Porta Switch CRS326 / Bridge |
| :--- | :--- | :--- | :--- | :--- |
| **`tux63`** | `if_e1` | `172.16.60.1/24` | `8c:90:2d:fd:9a:47` | `ether10` → `bridge60` |
| **`tux63`** | `if_mng` | `10.227.20.63/24` | `5c:f9:dd:70:99:94` | Rede de gestão do laboratório |
| **`tux64`** | `if_e1` | `172.16.60.254/24` | `ec:75:0c:c2:17:49` | `ether14` → `bridge60` |
| **`tux64`** | `if_e2` | `172.16.61.253/24` | `ec:75:0c:c2:3d:00` | `ether4` → `bridge61` (Exp. 3+) |
| **`tux64`** | `if_mng` | `10.227.20.64/24` | `5c:f9:dd:70:a8:14` | Rede de gestão do laboratório |
| **`tux62`** | `if_e1` | `172.16.61.1/24` | `8c:90:2d:fd:a6:09` | `ether3` → `bridge61` |
| **`tux62`** | `if_mng` | `10.227.20.62/24` | `5c:f9:dd:70:a7:48` | Rede de gestão do laboratório |
| **`RC` (MikroTik RB3011UiAS)** | `ether2` | `172.16.61.254/24` | `74:4d:28:eb:23:fc` | `ether6` → `bridge61` (Exp. 4+) |
| **`RC` (MikroTik RB3011UiAS)** | `ether1` | `172.16.1.69/24` | *(uplink WAN, NAT)* | Rede do laboratório (`172.16.1.0/24`) |
| **Servidor FTP** | `ftp.netlab.fe.up.pt` | `172.16.1.10` | — | Rede do laboratório (`172.16.1.0/24`) |
| **Servidor DNS** | `services.netlab.fe.up.pt` | `10.227.20.3` | — | Rede de gestão (`10.227.20.0/24`) |

---

## Experiência 1 — Configurar uma Rede IP

### Processo e Comandos Executados
1. Ligação de `tux63.if_e1` e `tux64.if_e1` ao Switch MikroTik (bridge predefinida).
2. Desativação do controlo do `NetworkManager` e configuração dos IPs:
   ```bash
   # tux63
   sudo nmcli device set if_e1 manage no
   sudo ifconfig if_e1 up
   sudo ifconfig if_e1 172.16.60.1/24

   # tux64
   sudo nmcli device set if_e1 manage no
   sudo ifconfig if_e1 up
   sudo ifconfig if_e1 172.16.60.254/24
   ```
3. Limpeza da entrada ARP no `tux63` (`sudo arp -d 172.16.60.254`), captura em `tux63.if_e1` (`exp1_tux63.pcapng`) e execução de `ping -c 5 172.16.60.254` (5 enviados, 5 recebidos, 0% perda, RTT médio `0.266 ms`).

![Experiência 1 — ARP e ICMP em tux63.if_e1](screenshots/exp1_arp_icmp.png)

### Respostas às Questões (Exp. 1)
- **O que são os pacotes ARP e para que servem?**  
  O *Address Resolution Protocol* (ARP) resolve um endereço IPv4 conhecido no endereço MAC (camada 2) correspondente na mesma rede local, permitindo encapsular o datagrama IP numa trama Ethernet.
- **Quais são os endereços MAC e IP dos pacotes ARP e porquê?**  
  No log `exp1_tux63.pcapng`:
  - **ARP Request** (pacote 1): MAC origem `8c:90:2d:fd:9a:47` (`tux63`), MAC destino `ff:ff:ff:ff:ff:ff` (*broadcast*, pois o `tux63` ainda desconhece o MAC do `tux64` após `arp -d`), perguntando `Who has 172.16.60.254? Tell 172.16.60.1`.
  - **ARP Reply** (pacote 2): MAC origem `ec:75:0c:c2:17:49` (`tux64`), MAC destino `8c:90:2d:fd:9a:47` (*unicast* direto para o `tux63`), respondendo `172.16.60.254 is at ec:75:0c:c2:17:49`.
- **Que pacotes são gerados pelo comando `ping`?**  
  O `ping` gera pacotes **ICMP Echo Request** (tipo 8, código 0) enviados pela origem e recebe **ICMP Echo Reply** (tipo 0, código 0) do destino.
- **Quais são os endereços MAC e IP dos pacotes de `ping`?**  
  - *Echo Request*: MAC `8c:90:2d:fd:9a:47 → ec:75:0c:c2:17:49`, IP `172.16.60.1 → 172.16.60.254`.
  - *Echo Reply*: MAC `ec:75:0c:c2:17:49 → 8c:90:2d:fd:9a:47`, IP `172.16.60.254 → 172.16.60.1`.
- **Como determinar se uma trama Ethernet recebida é ARP, IP ou ICMP?**  
  Pelo campo **EtherType** do cabeçalho Ethernet: `0x0806` indica **ARP**; `0x0800` indica **IPv4**. Dentro do cabeçalho IPv4, o campo **Protocol** indica o protocolo encapsulado: `1` corresponde a **ICMP** (enquanto `6` é TCP e `17` é UDP).
- **Como determinar o comprimento de uma trama recebida?**  
  Em Ethernet II, o comprimento é determinado pelo delimitador físico de fim de trama (e registado pelo Wireshark como *Frame Length*: `42 B` no ARP Request de saída, `60 B` no ARP Reply recebido com padding mínimo Ethernet sem FCS, e `98 B` nos pacotes ICMP = `14 B` Ethernet + `20 B` IPv4 + `64 B` ICMP). No cabeçalho IPv4 existe também o campo *Total Length* (`84 B`).
- **O que é a interface de loopback e qual é a sua importância?**  
  A interface `lo` (`127.0.0.1/8`) é uma interface virtual interna do sistema operativo que encaminha tráfego da própria máquina para si mesma sem sair pela placa de rede física. É essencial para comunicação inter-processos local (IPC), serviços internos do SO e testes de aplicações cliente/servidor sem depender de rede externa.

---

## Experiência 2 — Implementar Duas Bridges num Switch

### Processo e Comandos Executados
1. Configuração do Switch MikroTik CRS326 via porta série (`/dev/ttyS0` a 115200 bps) para isolar as portas em duas bridges (`bridge60` e `bridge61`):
   ```routeros
   /interface bridge add name=bridge60
   /interface bridge add name=bridge61
   /interface bridge port remove [find interface=ether10]
   /interface bridge port remove [find interface=ether14]
   /interface bridge port remove [find interface=ether3]
   /interface bridge port remove [find interface=ether4]
   /interface bridge port remove [find interface=ether6]
   /interface bridge port add bridge=bridge60 interface=ether10
   /interface bridge port add bridge=bridge60 interface=ether14
   /interface bridge port add bridge=bridge61 interface=ether3
   /interface bridge port add bridge=bridge61 interface=ether4
   /interface bridge port add bridge=bridge61 interface=ether6
   ```
2. Configuração do `tux62` (`172.16.61.1/24`), mantendo `tux64.if_e2` em `DOWN` e `icmp_echo_ignore_broadcasts=0`.
3. **Teste A (`exp2_unicast_tux63.pcapng`)**: `ping` de `tux63` para `tux64` (`172.16.60.254`, 0% perda) e para `tux62` (`172.16.61.1`, 100% perda).
4. **Teste B (`exp2_bcast60_tux63/64/62.pcapng`)**: captura simultânea nos 3 tuxes durante `ping -b -c 4 172.16.60.255` no `tux63` → `tux63` e `tux64` registaram **8 pacotes ICMP** (4 requests + 4 replies); `tux62` registou **0 pacotes ICMP**.
5. **Teste C (`exp2_bcast61_tux62/63/64.pcapng`)**: captura simultânea nos 3 tuxes durante `ping -b -c 4 172.16.61.255` no `tux62` → `tux62` enviou **4 pacotes ICMP**; `tux63` e `tux64` registaram **0 pacotes ICMP**.

![Experiência 2 — Prova dos 2 Domínios de Broadcast](screenshots/exp2_broadcast_domains.png)

### Respostas às Questões (Exp. 2)
- **Como configurar `bridge60`?**  
  Cria-se a bridge com `/interface bridge add name=bridge60`, removem-se as portas de `tux63` (`ether10`) e `tux64` (`ether14`) da `bridge` predefinida com `/interface bridge port remove [find interface=etherX]`, e adicionam-se a `bridge60` com `/interface bridge port add bridge=bridge60 interface=etherX`.
- **Quantos domínios de broadcast existem? Como se conclui a partir dos logs?**  
  Existem **2 domínios de broadcast** independentes (`bridge60` e `bridge61`). Nos logs capturados em simultâneo, o `ping -b 172.16.60.255` enviado pelo `tux63` chega apenas ao `tux64` (8 pacotes ICMP) e **não aparece** em `exp2_bcast60_tux62.pcapng` (0 pacotes); reciprocamente, o `ping -b 172.16.61.255` enviado pelo `tux62` **não aparece** nem no `tux63` nem no `tux64` (0 pacotes em ambos), demonstrando o isolamento de camada 2 entre bridges.

---

## Experiência 3 — Configurar um Router em Linux (`tux64`)

### Processo e Comandos Executados
1. Transformação do `tux64` em router entre `bridge60` e `bridge61`:
   ```bash
   # No tux64
   sudo ip addr replace 172.16.61.253/24 dev if_e2
   sudo ip link set if_e2 up
   sudo sysctl -w net.ipv4.ip_forward=1
   sudo sysctl -w net.ipv4.icmp_echo_ignore_broadcasts=0
   sudo iptables -P FORWARD ACCEPT
   sudo iptables -F FORWARD

   # Rotas estáticas nos extremos
   # tux63:
   sudo ip route replace 172.16.61.0/24 via 172.16.60.254
   # tux62:
   sudo ip route replace 172.16.60.0/24 via 172.16.61.253
   ```
2. **Teste A (`exp3_tux63_pings.pcapng`)**: `tux63` fez ping com 0% perda para `172.16.60.254` (`ttl=64`), `172.16.61.253` (`ttl=64`) e `172.16.61.1` (`ttl=63`, confirmando 1 salto de router).
3. **Teste B (`exp3_tux64_e1.pcapng` e `exp3_tux64_e2.pcapng`)**: após limpar as tabelas ARP nos 3 tuxes (`ip neigh flush`), capturou-se em simultâneo nas duas interfaces do `tux64` durante `ping -c 4 172.16.61.1` no `tux63` — **ambas as interfaces capturaram 4 pacotes ARP e 8 pacotes ICMP**.

![Experiência 3 — Capturas simultâneas em tux64.if_e1 e tux64.if_e2](screenshots/exp3_router_linux_e1_e2.png)

### Respostas às Questões (Exp. 3)
- **Que rotas existem nos tuxes e qual o seu significado?**  
  - `tux63`: rede local `172.16.60.0/24` direta via `if_e1` (`U`), rota estática `172.16.61.0/24` via gateway `172.16.60.254` (`UG`), gestão `10.227.20.0/24` e default `0.0.0.0/0` via `10.227.20.254` (`if_mng`).
  - `tux64`: ligado diretamente a ambas as sub-redes (`172.16.60.0/24` em `if_e1` e `172.16.61.0/24` em `if_e2`), não precisando de gateway para encaminhar entre elas.
  - `tux62`: rede local `172.16.61.0/24` direta via `if_e1`, rota estática `172.16.60.0/24` via gateway `172.16.61.253` (`UG`).
- **Que informação contém cada entrada da tabela de encaminhamento (`route -n`)?**  
  `Destination` (rede/host destino), `Gateway` (próximo salto IP, ou `0.0.0.0` se ligado diretamente), `Genmask` (máscara de rede), `Flags` (`U` = ativa, `G` = usa gateway, `H` = host), `Metric` (custo/prioridade), `Ref`/`Use` e `Iface` (interface de saída).
- **Que mensagens ARP e MACs associados são observados e porquê?**  
  - Em `tux64.if_e1` (`bridge60`): `tux63` envia ARP Request broadcast por `172.16.60.254` (o seu gateway, **não** pelo IP remoto `172.16.61.1`), recebendo o MAC `ec:75:0c:c2:17:49`.
  - Em `tux64.if_e2` (`bridge61`): `tux64` envia ARP Request broadcast por `172.16.61.1` (`tux62`), recebendo o MAC `8c:90:2d:fd:a6:09`.
- **Que pacotes ICMP são observados e porquê?**  
  São observados 4 pares *ICMP Echo Request* / *Echo Reply* em ambas as interfaces do `tux64`, pois o kernel com `ip_forward=1` reencaminha os pedidos de `if_e1 → if_e2` e as respostas de `if_e2 → if_e1`.
- **Quais são os endereços IP e MAC associados aos pacotes ICMP e porquê?**  
  Os **endereços IP mantêm-se fim-a-fim** (`172.16.60.1 ↔ 172.16.61.1`), enquanto os **endereços MAC mudam em cada salto de camada 2**:
  - Em `bridge60` (`if_e1`): `8c:90:2d:fd:9a:47` (`tux63`) ↔ `ec:75:0c:c2:17:49` (`tux64.if_e1`).
  - Em `bridge61` (`if_e2`): `ec:75:0c:c2:3d:00` (`tux64.if_e2`) ↔ `8c:90:2d:fd:a6:09` (`tux62`).

---

## Experiência 4 — Configurar um Router Comercial (MikroTik RC) e Implementar NAT

### Processo e Comandos Executados
1. Configuração do Router MikroTik RB3011UiAS (`RC`) via consola série (`ether1 = 172.16.1.69/24`, `ether2 = 172.16.61.254/24`):
   ```routeros
   /ip address add address=172.16.1.69/24 interface=ether1
   /ip address add address=172.16.61.254/24 interface=ether2
   /ip route add dst-address=0.0.0.0/0 gateway=172.16.1.254
   /ip route add dst-address=172.16.60.0/24 gateway=172.16.61.253
   /ip firewall nat add chain=srcnat action=masquerade out-interface=ether1
   ```
2. Adição de rotas para `172.16.1.0/24`: em `tux63` via `172.16.60.254`; em `tux64` e `tux62` via `172.16.61.254`.
3. **Verificação de conectividade (`exp4_tux63_all_ifaces.pcapng`)**: `tux63` pingou todas as interfaces (`172.16.60.254`, `172.16.61.253`, `172.16.61.1`, `172.16.61.254`, `172.16.1.69`) com 0% perda.
4. **ICMP Redirect e Traceroute**:
   - Com `accept_redirects=0` e rota de `tux62` para `172.16.60.0/24` via `RC` (`172.16.61.254`): `exp4_tux62_no_redirect_ping.pcapng` mostra o `RC` a enviar *ICMP Redirect* nos pedidos seguintes (`seq 2–4`), mas `tux62` ignora-os e continua a enviar ao MAC do `RC` (`74:4d:28:eb:23:fc`). O `traceroute` (`exp4_tux62_no_redirect_tr.pcapng`) apresenta **3 saltos**: `172.16.61.254 → 172.16.61.253 → 172.16.60.1`.
   - Com rota direta via `tux64` (`172.16.61.253`), o `traceroute` (`exp4_tux62_via_tux64_tr.pcapng`) reduz para **2 saltos**: `172.16.61.253 → 172.16.60.1`.
   - Com `accept_redirects=1` e rota via `RC` (`exp4_tux62_with_redirect.pcapng`), após o *ICMP Redirect (New nexthop: 172.16.61.253)* no `seq=3`, os pings seguintes (`seq=4, 5`) saem diretamente para o MAC do `tux64` (`ec:75:0c:c2:3d:00`) e o RTT cai de `0.582 ms` para `0.507 ms`.
5. **NAT Ativo vs. Desativado**:
   - Com NAT ativo (`exp4_tux63_ftp_nat_on.pcapng`): `ping 172.16.1.10` no `tux63` tem **0% perda** (`ttl=62`, RTT `0.583 ms`).
   - Com `/ip firewall nat disable 0` (`exp4_tux63_ftp_nat_off.pcapng`): **100% perda** (4 Echo Requests enviados, 0 Replies).

![Experiência 4 — ICMP Redirect (desativado vs. ativado)](screenshots/exp4_icmp_redirect.png)
![Experiência 4 — Traceroute (3 saltos via RC vs. 2 saltos via tux64)](screenshots/exp4_traceroute_paths.png)
![Experiência 4 — NAT Ativo vs. NAT Desativado](screenshots/exp4_nat_on_vs_off.png)

### Respostas às Questões (Exp. 4)
- **Como configurar uma rota estática num router comercial (MikroTik)?**  
  Com `/ip route add dst-address=172.16.60.0/24 gateway=172.16.61.253` (e `/ip route add dst-address=0.0.0.0/0 gateway=172.16.1.254` para a rota por omissão).
- **Quais os caminhos seguidos pelos pacotes, com e sem ICMP Redirect, e porquê?**  
  - **Sem aceitar redirect** (`accept_redirects=0`, rota via `RC`): na ida o pacote segue um caminho subótimo `tux62 → RC (74:4d:28:eb:23:fc) → tux64 (ec:75:0c:c2:3d:00) → tux63`; no regresso `tux64` entrega diretamente ao `tux62` (`tux63 → tux64 → tux62`, encaminhamento assimétrico).
  - **Aceitando redirect** (`accept_redirects=1`): ao detetar que o próximo salto (`tux64`, `172.16.61.253`) está na mesma sub-rede (`bridge61`) de onde o pacote chegou, o `RC` envia uma mensagem *ICMP Redirect* ao `tux62`, que atualiza a sua cache de rotas e passa a enviar os pacotes seguintes diretamente ao `tux64` (`tux62 → tux64 → tux63`), eliminando o salto redundante no `RC`.
- **Como configurar NAT num router comercial?**  
  Com `/ip firewall nat add chain=srcnat action=masquerade out-interface=ether1` (ou `out-interface-list=WAN`), podendo ser desativado/reativado com `/ip firewall nat disable 0` / `enable 0`.
- **O que faz o NAT?**  
  O *Source NAT (Masquerade)* traduz o endereço IP (e porto, em TCP/UDP) de origem privado dos pacotes que saem por `ether1` (ex.: `172.16.60.1`) para o endereço público/uplink do router (`172.16.1.69`), mantendo uma tabela de tradução de sessões para fazer a tradução inversa nas respostas de retorno.
- **O que acontece quando `tux63` faz ping ao servidor FTP com o NAT desativado? Porquê?**  
  Os *Echo Requests* chegam ao servidor FTP (`172.16.1.10`), mas o `tux63` não recebe nenhuma resposta (**100% perda**). Sem NAT, o pacote chega ao servidor com IP de origem `172.16.60.1`, uma rede privada interna da bancada 6 que os routers do laboratório não conhecem na sua tabela de encaminhamento — logo os *Echo Replies* não conseguem regressar.

---

## Experiência 5 — DNS

### Processo e Comandos Executados
1. Configuração de `/etc/resolv.conf` nos 3 tuxes com `nameserver 10.227.20.3`.
2. Captura em `tux63.if_mng` (`exp5_tux63_dns.pcapng`) durante `ping -c 2 ftp.netlab.fe.up.pt` (resolvido para `172.16.1.10`, 0% perda), `ping -c 2 example.com` (resolvido para `104.20.23.154` e `172.66.147.243` + registos `AAAA`, 0% perda) e `ping -c 2 google.com` (resolvido para `64.233.166.101`, `AAAA 2a00:1450:4003:818::200e` e `PTR wm-in-f101.1e100.net`, 0% perda).

![Experiência 5 — Queries e Respostas DNS (UDP/53)](screenshots/exp5_dns_queries.png)

### Respostas às Questões (Exp. 5)
- **Como configurar o serviço DNS num host Linux?**  
  Editando `/etc/resolv.conf` e especificando o endereço IP do servidor de nomes:
  ```text
  nameserver 10.227.20.3
  ```
- **Que pacotes são trocados pelo DNS e que informação é transportada?**  
  O cliente envia mensagens **DNS Query** sobre **UDP (porto destino 53)** para `10.227.20.3` e recebe **DNS Response**. Cada mensagem transporta um *Transaction ID*, *Flags* (query/response, recursão, código de erro), secção *Question* (nome de domínio, tipo de registo — ex. `A` para IPv4, `AAAA` para IPv6, `PTR` para resolução inversa — e classe `IN`) e secção *Answer* com os registos resolvidos, o respetivo **TTL** e os endereços IP (ex.: `ftp.netlab.fe.up.pt → 172.16.1.10`, `example.com → 104.20.23.154`, `google.com → 64.233.166.101` e `PTR → wm-in-f101.1e100.net`).

---

## Experiência 6 — Ligações TCP e Aplicação FTP (`download.c`)

### Processo e Comandos Executados
1. Compilação da aplicação [download.c](file:///home/vasco/Desktop/RC/RC/lab2/download.c) em `tux63` e `tux62` (`gcc -Wall -Wextra -Werror -O2`, 0 warnings).
2. **Teste A — Transferência simples (`exp6_tux63_single_ftp.pcapng`)**:
   - Modo anónimo: `./download ftp://ftp.netlab.fe.up.pt/pub/teste.txt` → sucesso (`6 bytes`, conteúdo `teste`), usando porta de controlo `21` e porta de dados passiva `40907` (`159×256 + 203`).
   - Modo autenticado: `./download ftp://rcom:rcom@ftp.netlab.fe.up.pt/var/ftp/pipe.txt` → sucesso (`191 bytes`), com retry automático para `/var/ftp/pipe.txt`.
3. **Teste B — Controlo de congestão e 2 ligações simultâneas (`exp6_tux63_dual_tcp.pcapng`)**:
   - Transferência de `ftp://ftp.netlab.fe.up.pt/pub/ubuntu-26.04-desktop-amd64.iso` em `tux63` durante 12 s (**139 694 pacotes TCP**: 82 063 segmentos de dados + 57 631 ACKs/controlo; **606,52 MB** transferidos).
   - Entre `t ≈ 4 s` e `t ≈ 9 s`, arrancou-se uma **2.ª transferência simultânea** do mesmo ficheiro em `tux62`:
     - **Fase 1 (`0–4 s`, só `tux63`)**: débito médio de **522,6 Mbps** (pico 532,8 Mbps).
     - **Fase 2 (`4–9 s`, `tux63` + `tux62` simultâneos)**: débito médio cai para **292,5 Mbps** (mínimo ~215 Mbps).
     - **Fase 3 (`9–12 s`, recuperação após término de `tux62`)**: débito médio recupera imediatamente para **511,3 Mbps**.

![Experiência 6 — Controlo FTP e Dados TCP (exp6_tux63_single_ftp.pcapng)](screenshots/exp6_ftp_control_and_data.png)
![Experiência 6 — Evolução do Débito TCP com 2.ª Ligação Simultânea](screenshots/exp6_tcp_throughput_dual.png)

### Respostas às Questões (Exp. 6)
- **Quantas ligações TCP são abertas pela aplicação FTP?**  
  São abertas **duas ligações TCP independentes**: uma **ligação de controlo** (para o porto `21` do servidor) e uma **ligação de dados** (aberta pelo cliente em modo passivo para o IP e porto devolvidos pelo servidor na resposta `227` ao comando `PASV`, ex.: `172.16.1.10:40907`).
- **Em que ligação é transportada a informação de controlo FTP?**  
  Na **ligação de controlo** (porto destino `21`), onde circulam todos os comandos (`USER`, `PASS`, `TYPE I`, `PASV`, `RETR`, `QUIT`) e respetivos códigos de resposta (`220`, `331`, `230`, `200`, `227`, `150`, `226`, `221`).
- **Quais são as fases de uma ligação TCP?**  
  1. **Estabelecimento** (*3-way handshake*: `SYN` → `SYN, ACK` → `ACK`).  
  2. **Transferência de dados** (segmentos `PSH, ACK` e `ACK`).  
  3. **Terminação** (`FIN, ACK` de cada extremidade seguido do `ACK` final).
- **Como funciona o mecanismo ARQ do TCP? Quais os campos relevantes e o que se observa nos logs?**  
  O TCP garante entrega fiável e ordenada usando confirmações positivas acumulativas (*Go-Back-N* / *Selective Repeat* com SACK) e retransmissão por *timeout* (RTO) ou 3 ACKs duplicados (*Fast Retransmit*). Os campos relevantes são **Sequence Number**, **Acknowledgement Number**, flags (`ACK`, `SYN`, `FIN`, `RST`), **Window Size** (controlo de fluxo) e **Checksum**. Nos logs observa-se o avanço monotónico de `seq` e `ack` em função do comprimento dos dados transferidos.
- **Como funciona o controlo de congestão TCP? Como evoluiu o débito ao longo do tempo?**  
  O emissor mantém uma janela de congestão interna (`cwnd`, não transmitida no cabeçalho TCP; o campo *Window Size* do cabeçalho indica a janela de receção `rwnd` com *Window Scaling*). Na fase inicial (*Slow Start*), `cwnd` cresce exponencialmente até atingir `ssthresh` ou ocorrer perda, passando depois a *Congestion Avoidance* (crescimento linear aditivo, reduzindo multiplicativamente perante congestão — AIMD). No gráfico real (`exp6_tcp_throughput_dual.png`), o débito em `tux63` sobe rapidamente no arranque até estabilizar próximo de **~500–530 Mbps** (capacidade efetiva do router/link).
- **O débito de uma ligação TCP é afetado pelo aparecimento de uma segunda ligação TCP? Como?**  
  **Sim.** Como se vê claramente em `exp6_tcp_throughput_dual.png`, quando a 2.ª transferência arranca em `tux62` (`t ≈ 4 s`), ambas as ligações passam a partilhar o mesmo enlace gargalo (entre o servidor FTP, o `RC` e `bridge61`), fazendo o débito do `tux63` **cair para aproximadamente metade (~215–300 Mbps)** devido ao ajuste justo (*fairness*) das janelas de congestão TCP. Assim que a ligação do `tux62` termina (`t ≈ 9 s`), o TCP volta a sondar largura de banda disponível e o débito do `tux63` **recupera imediatamente para ~525 Mbps**.
