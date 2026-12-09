#!/usr/bin/env python3
"""
Simulador do Canal do Laboratório (Cabo Virtual com CLI interativo)
Permite executar no teu PC exatamente os 6 testes da demonstração.
Cria os links virtuais /tmp/ttyS10 e /tmp/ttyS11.
"""
import os
import pty
import tty
import select
import sys
import random
import time

TXDEV = "/tmp/ttyS10"
RXDEV = "/tmp/ttyS11"

# Limpar links residuais
for p in [TXDEV, RXDEV]:
    if os.path.exists(p) or os.path.islink(p):
        try:
            os.remove(p)
        except OSError:
            pass

# Criar dois pares de pseudoterminais
m_tx, s_tx = pty.openpty()
m_rx, s_rx = pty.openpty()

tty.setraw(s_tx)
tty.setraw(s_rx)

os.symlink(os.ttyname(s_tx), TXDEV)
os.symlink(os.ttyname(s_rx), RXDEV)

os.set_blocking(m_tx, False)
os.set_blocking(m_rx, False)
os.set_blocking(sys.stdin.fileno(), False)

cable_on = True
cut_rx2tx = False  # Para o Teste 6 (desligar apenas Rx -> Tx)
ber = 0.0

print("="*60)
print("CABO VIRTUAL ATIVO")
print(f"Emissor (Tx) : {TXDEV}")
print(f"Recetor (Rx) : {RXDEV}")
print("="*60)
print("Comandos disponíveis durante o teste:")
print("  off        : Desliga o canal completamente (Testes 4 e 6)")
print("  on         : Religa o canal (Testes 4 e 6)")
print("  cut_rx2tx  : Desliga APENAS o canal Rx -> Tx (Teste 6 - Duplicados)")
print("  ber <val>  : Injeta ruído aleatório (ex: ber 0.001) (Teste 5)")
print("  ber 0      : Desliga o ruído")
print("  status     : Mostra o estado atual do canal")
print("  quit       : Termina o cabo")
print("="*60)

def apply_noise(data, bit_error_rate):
    if bit_error_rate <= 0:
        return data
    ba = bytearray(data)
    for i in range(len(ba)):
        # Probabilidade de pelo menos 1 bit no byte sofrer erro: 1 - (1 - ber)^8
        p_byte = 1.0 - ((1.0 - bit_error_rate) ** 8)
        if random.random() < p_byte:
            # Inverte um bit aleatório
            ba[i] ^= (1 << random.randint(0, 7))
    return bytes(ba)

try:
    while True:
        rlist, _, _ = select.select([m_tx, m_rx, sys.stdin.fileno()], [], [], 0.01)

        # Tratar comandos do utilizador
        if sys.stdin.fileno() in rlist:
            line = sys.stdin.readline()
            if not line:
                break
            cmd = line.strip().split()
            if not cmd:
                continue
            action = cmd[0].lower()
            if action == "off":
                cable_on = False
                print("[CABO] Canal DESLIGADO (off)")
            elif action == "on":
                cable_on = True
                cut_rx2tx = False
                print("[CABO] Canal LIGADO (on)")
            elif action == "cut_rx2tx":
                cut_rx2tx = True
                print("[CABO] Canal Rx -> Tx CORTADO (confirmações RR bloqueadas!)")
            elif action == "ber":
                if len(cmd) > 1:
                    try:
                        ber = float(cmd[1])
                        print(f"[CABO] BER ajustado para {ber}")
                    except ValueError:
                        print("Valor de BER inválido")
                else:
                    print(f"[CABO] BER atual: {ber}")
            elif action == "status":
                print(f"[CABO] Estado: canal={'LIGADO' if cable_on else 'DESLIGADO'}, cut_rx2tx={cut_rx2tx}, ber={ber}")
            elif action in ("quit", "exit", "q"):
                break
            else:
                print(f"Comando desconhecido: {action}")

        # Tx -> Rx
        if m_tx in rlist:
            try:
                data = os.read(m_tx, 4096)
                if data and cable_on:
                    if ber > 0:
                        data = apply_noise(data, ber)
                    os.write(m_rx, data)
            except OSError:
                pass

        # Rx -> Tx
        if m_rx in rlist:
            try:
                data = os.read(m_rx, 4096)
                if data and cable_on and not cut_rx2tx:
                    os.write(m_tx, data)
            except OSError:
                pass

finally:
    for p in [TXDEV, RXDEV]:
        if os.path.exists(p) or os.path.islink(p):
            try:
                os.remove(p)
            except OSError:
                pass
    os.close(m_tx)
    os.close(s_tx)
    os.close(m_rx)
    os.close(s_rx)
    print("\n[CABO] Encerrado.")
