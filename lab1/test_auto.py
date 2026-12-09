#!/usr/bin/env python3
"""
Executa os testes 4 e 6 com temporização automática exata para veres o comportamento.
Uso:
  python3 test_auto.py 4   (Testa corte do canal com retransmissão)
  python3 test_auto.py 6   (Testa corte de confirmações RR com tramas duplicadas)
"""
import sys
import subprocess
import time

if len(sys.argv) < 2 or sys.argv[1] not in ("4", "6"):
    print("Uso: python3 test_auto.py 4   ou   python3 test_auto.py 6")
    sys.exit(1)

test_num = int(sys.argv[1])

print(f"\n==========================================")
print(f"  A EXECUTAR TESTE {test_num} COM CORTE TEMPORIZADO")
print(f"==========================================")

# 1. Iniciar cabo
cable = subprocess.Popen(['python3', 'sim_cable.py'], stdin=subprocess.PIPE, stdout=subprocess.DEVNULL, text=True)
time.sleep(0.5)

# 2. Iniciar Rx
rx = subprocess.Popen(['./bin/main', '/tmp/ttyS11', '9600', 'rx', f'/tmp/out_test{test_num}.gif'])
time.sleep(0.1)

# 3. Iniciar Tx
tx = subprocess.Popen(['./bin/main', '/tmp/ttyS10', '9600', 'tx', 'penguin.gif'])

# 4. Deixar a transferência arrancar
time.sleep(0.4)

if test_num == 4:
    print("\n[TESTE 4] >> A CORTAR O CANAL (off) DURANTE 4.5 SEGUNDOS...")
    cable.stdin.write('off\n')
    cable.stdin.flush()
    time.sleep(4.5)
    print("[TESTE 4] >> A RELIGAR O CANAL (on)... A recuperar por retransmissão!\n")
    cable.stdin.write('on\n')
    cable.stdin.flush()
elif test_num == 6:
    print("\n[TESTE 6] >> A CORTAR CONFIRMAÇÕES Rx -> Tx (cut_rx2tx) DURANTE 4.5 SEGUNDOS...")
    cable.stdin.write('cut_rx2tx\n')
    cable.stdin.flush()
    time.sleep(4.5)
    print("[TESTE 6] >> A RELIGAR CONFIRMAÇÕES (on)... O Rx vai detetar trama duplicada e responder RR!\n")
    cable.stdin.write('on\n')
    cable.stdin.flush()

# Aguardar conclusão
tx.wait()
rx.wait()

cable.stdin.write('quit\n')
cable.stdin.flush()
cable.wait()

# Validar diff
diff_res = subprocess.run(['diff', '-s', 'penguin.gif', f'/tmp/out_test{test_num}.gif'], capture_output=True, text=True)
print("\n" + "="*42)
print("RESULTADO DO TESTE DE INTEGRIDADE:")
print(diff_res.stdout.strip())
print("="*42 + "\n")
