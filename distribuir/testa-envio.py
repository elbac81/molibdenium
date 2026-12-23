#!/usr/bin/env python3
"""Testa os dois envios por FTP (publicar-zips.sh e publicar-site.sh) contra um servidor local que falha de proposito.

pip install pyftpdlib; python3 distribuir/testa-envio.py   (uns 20 s; tudo numa pasta temporaria)
"""
import functools, http.server, logging, os, pathlib, socketserver, subprocess, sys, tempfile, threading, time
from pyftpdlib.authorizers import DummyAuthorizer
from pyftpdlib.handlers import FTPHandler
from pyftpdlib.servers import FTPServer

logging.basicConfig(level=logging.CRITICAL)
RAIZ = pathlib.Path(__file__).resolve().parent.parent
falhas = 0


class Mudo(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *a): pass


def corre(nome, script, derruba, esperado, password="certa", perde_troca=False, pausas="0 0 0 0", outra=False):
    """derruba(n): se a ligacao n (a contar do 1) cai logo ao entrar. Devolve (saida, ligacoes, entradas falhadas)."""
    global falhas
    with tempfile.TemporaryDirectory() as t:
        t = pathlib.Path(t); servido = t / "servido"; (servido / "download").mkdir(parents=True); zips = t / "zips"; zips.mkdir()
        for f in ("Tonedraw-Windows.zip", "Tonedraw-Setup.exe", "Tonedraw-codigo-fonte.zip"):
            (zips / f).write_bytes(os.urandom(300_000)); (servido / "download" / f).write_bytes(b"antigo")
        (zips / "versao.txt").write_text("versao=9.99\n"); (servido / "index.html").write_text("antiga")
        conta = {"ligacoes": 0, "recusas": 0, "perdidas": 0}

        class H(FTPHandler):
            def on_connect(self):
                conta["ligacoes"] += 1
                if derruba(conta["ligacoes"]): self.close()
            def on_login_failed(self, *a): conta["recusas"] += 1
            def ftp_RNTO(self, path):
                r = FTPHandler.ftp_RNTO(self, path)
                if perde_troca and conta["perdidas"] == 0:
                    conta["perdidas"] = 1; self.close()   # a troca fez-se, a resposta perdeu-se
                return r
        H.authorizer = DummyAuthorizer(); H.authorizer.add_user("u", "certa", str(servido), perm="elradfmwMT"); H.auth_failed_timeout = 0
        ftp = FTPServer(("127.0.0.1", 0), H); threading.Thread(target=ftp.serve_forever, daemon=True).start()
        web = socketserver.ThreadingTCPServer(("127.0.0.1", 0), functools.partial(Mudo, directory=str(servido)))
        threading.Thread(target=web.serve_forever, daemon=True).start()
        env = dict(os.environ, FTP_HOST="127.0.0.1:%d" % ftp.address[1], FTP_USERNAME="u", FTP_PASSWORD=password, PUBLICAR_SEM_TLS="1",
                   SITE="http://127.0.0.1:%d" % web.server_address[1], FTP_PAUSAS=pausas, no_proxy="127.0.0.1", NO_PROXY="127.0.0.1")
        env.pop("ANTES", None); saida = t / "saida.txt"; saida.write_text("")
        if outra: env.update(OUTRA_MAQUINA="1", GITHUB_OUTPUT=str(saida))
        r = subprocess.run(["bash", "distribuir/" + script] + ([str(zips)] if "zips" in script else []), cwd=RAIZ, env=env,
                           capture_output=True, text=True, timeout=120)
        if "zips" in script:
            chegou = all((servido / "download" / f.name).exists() and (servido / "download" / f.name).read_bytes() == f.read_bytes() for f in zips.iterdir())
            limpo = not list((servido / "download").glob("*.a-enviar"))
        else:
            chegou = (servido / "index.html").read_bytes() == (RAIZ / "distribuir/site/index.html").read_bytes(); limpo = True
        pediu = saida.read_text().strip() == "outra=sim"; ftp.close_all(); web.shutdown()
    ok = (r.returncode == 0 and chegou and limpo) if esperado == "chega" else (r.returncode != 0 and not chegou and "::error::" in r.stdout)
    if esperado == "outra": ok = r.returncode == 0 and not chegou and pediu
    else: ok = ok and not pediu
    if password != "certa": ok = ok and conta["recusas"] == 1   # nao insiste com a password errada
    falhas += not ok
    print("%s %s (%d ligacoes, %d repeticoes)" % ("OK   " if ok else "FALHA", nome, conta["ligacoes"], r.stderr.count("repete-se")))
    if not ok: print(r.returncode, conta, r.stdout[-1500:], r.stderr[-1500:])


Z, S = "publicar-zips.sh", "publicar-site.sh"
corre("zips: servidor bom", Z, lambda n: False, "chega")
corre("zips: as 3 primeiras ligacoes caem", Z, lambda n: n <= 3, "chega")
corre("zips: cai uma ligacao em cada 3", Z, lambda n: n % 3 == 0, "chega")
corre("zips: a resposta da troca de nome perde-se", Z, lambda n: False, "chega", perde_troca=True)
corre("zips: o servidor nunca responde: desiste ao fim de 5 vezes", Z, lambda n: True, "falha")
corre("zips: password errada: para logo", Z, lambda n: False, "falha", password="errada")
corre("zips: nao responde a esta maquina: pede outra", Z, lambda n: True, "outra", outra=True)
corre("zips: password errada nao pede outra maquina", Z, lambda n: False, "falha", password="errada", outra=True)
corre("zips: com outra maquina a espera, o normal e chegar", Z, lambda n: n == 1, "chega", outra=True)
corre("site: nao responde a esta maquina: pede outra", S, lambda n: True, "outra", outra=True)
corre("site: cai uma ligacao em cada 3", S, lambda n: n % 3 == 0, "chega")
corre("site: password errada: para logo", S, lambda n: False, "falha", password="errada")
print("Todos os envios passaram." if not falhas else "%d envio(s) falharam." % falhas)
sys.exit(bool(falhas))
