#!/usr/bin/env python3
"""Gera as pilhas "colapsadas" do FlameGraph ("raiz;...;folha <amostras>")
e um resumo do tempo próprio por função e por linha.

Entrada: o export XML da tabela time-profile do xctrace (macOS), ou, com
--colapsado, pilhas já colapsadas (Linux: perf script | stackcollapse-perf.pl),
às quais só se aplicam --raiz, a dobra da recursão e o resumo por função.

Uso:
  colapsar.py <time-profile.xml> <binário> [opções] > colapsado.txt
  colapsar.py --colapsado <pilhas.txt> <binário> [opções] > colapsado.txt

  <binário>            caminho do executável perfilado (o nome filtra o
                       processo; com um .dSYM ao lado, os frames inlinados
                       pelo LTO são expandidos via atos -i)
  --raiz FUNÇÃO        mantém só as pilhas que passam por FUNÇÃO, a partir
                       dela (ex.: Search::pensar, para ignorar init e
                       limpar_tt do bench)
  --manter-recursao    não dobra a recursão (por padrão, uma função que
                       reaparece na pilha volta à primeira ocorrência, e
                       pesquisa/pesquisa_rapida viram um bloco cada)
  --resumo ARQUIVO     grava o ranking de tempo próprio e inclusivo
  --top N              linhas por ranking no resumo (padrão 30)

O xctrace grava cada frame/pilha/processo uma vez (id=) e depois só os
referencia (ref=); as referências são resolvidas aqui.
"""
import argparse
import collections
import os
import re
import subprocess
import sys
import xml.etree.ElementTree as ET


def sem_parametros(nome):
    """'Search::pesquisa(Estado&, int) const' -> 'Search::pesquisa'."""
    nome = nome.strip()
    if nome.endswith(" const"):
        nome = nome[: -len(" const")]
    if not nome.endswith(")"):
        return nome
    nivel = 0
    for i in range(len(nome) - 1, -1, -1):
        if nome[i] == ")":
            nivel += 1
        elif nome[i] == "(":
            nivel -= 1
            if nivel == 0:
                return nome[:i] if i > 0 else nome
    return nome


ATOS_LINHA = re.compile(r"^(.*) \(in [^)]*\)(?: \(([^)]*)\))?$")


def simbolizar(binario, carga, enderecos):
    """endereço -> lista [(função, 'arquivo:linha'), ...] da mais externa para
    a mais interna (inlinada). Usa atos -i, que lê o .dSYM ao lado."""
    resultado = {}
    enderecos = sorted(enderecos)
    for i in range(0, len(enderecos), 2000):
        lote = enderecos[i:i + 2000]
        saida = subprocess.run(
            ["atos", "-o", binario, "-l", carga, "-i"] + lote,
            capture_output=True, text=True, check=True).stdout
        # Uma cadeia por endereço, separadas por linha em branco.
        cadeias = saida.strip("\n").split("\n\n")
        if len(cadeias) != len(lote):
            return {}  # formato inesperado: segue sem expandir
        for end, cadeia in zip(lote, cadeias):
            frames = []
            for linha in cadeia.splitlines():
                m = ATOS_LINHA.match(linha.strip())
                if m:
                    frames.append((sem_parametros(m.group(1)).replace(";", ":"),
                                   m.group(2) or ""))
            if frames:
                resultado[end] = list(reversed(frames))
    return resultado


def main():
    ap = argparse.ArgumentParser(add_help=True, usage=__doc__)
    ap.add_argument("xml")
    ap.add_argument("binario")
    ap.add_argument("--raiz")
    ap.add_argument("--manter-recursao", action="store_true")
    ap.add_argument("--resumo")
    ap.add_argument("--top", type=int, default=30)
    ap.add_argument("--colapsado", action="store_true")
    a = ap.parse_args()

    if a.colapsado:
        pilhas_prontas = collections.Counter()
        with open(a.xml) as f:
            for linha in f:
                linha = linha.rstrip("\n")
                if not linha.strip():
                    continue
                pilha, n = linha.rsplit(" ", 1)
                nomes = tuple(sem_parametros(x) for x in pilha.split(";"))
                pilhas_prontas[nomes] += int(n)
        processar(a, [(list(p), n, "") for p, n in pilhas_prontas.items()])
        return

    alvo = os.path.basename(a.binario)
    fmt = {}       # id -> fmt (processo)
    binarios = {}  # id -> (nome, load-addr)
    frames = {}    # id -> (nome, addr, nome do binário, load-addr)
    pilhas = {}    # id -> tupla de ids de frame, raiz primeiro
    contagem = collections.Counter()  # tupla de ids -> amostras

    for _, el in ET.iterparse(a.xml, events=("end",)):
        tag = el.tag
        ident = el.get("id")
        if tag == "binary" and ident is not None:
            binarios[ident] = (el.get("name", ""), el.get("load-addr", ""))
        elif tag == "frame" and ident is not None:
            b = el.find("binary")
            info = ("", "")
            if b is not None:
                info = binarios.get(b.get("ref") or b.get("id"), ("", ""))
            frames[ident] = (el.get("name") or el.get("addr", "?"),
                             el.get("addr", ""), info[0], info[1])
        elif tag == "process" and ident is not None:
            fmt[ident] = el.get("fmt", "")
        elif tag == "tagged-backtrace" and ident is not None:
            ids = [f.get("ref") or f.get("id") for f in el.findall("frame")]
            pilhas[ident] = tuple(reversed(ids))
        elif tag == "row":
            proc = el.find("process")
            bt = el.find("tagged-backtrace")
            if proc is not None and bt is not None:
                ref = proc.get("ref")
                nome_proc = fmt.get(ref, "") if ref else proc.get("fmt", "")
                if nome_proc.startswith(alvo + " "):
                    pilha = pilhas.get(bt.get("ref") or bt.get("id"))
                    if pilha:
                        contagem[pilha] += 1
            el.clear()

    # Expande os frames do próprio binário (inlining do LTO) via atos.
    enderecos, carga = set(), None
    for pilha in contagem:
        for fid in pilha:
            nome, addr, bnome, bcarga = frames[fid]
            if bnome == alvo and addr:
                enderecos.add(addr)
                carga = bcarga
    expandidos = {}
    if enderecos and carga and os.path.isdir(a.binario + ".dSYM"):
        try:
            expandidos = simbolizar(a.binario, carga, enderecos)
        except (OSError, subprocess.CalledProcessError) as e:
            print("aviso: atos falhou (%s); sem frames inlinados" % e, file=sys.stderr)
    elif enderecos:
        print("aviso: sem %s.dSYM; frames inlinados não serão expandidos"
              % a.binario, file=sys.stderr)

    amostras = []
    for pilha, n in contagem.items():
        nomes, linha_folha = [], ""
        for fid in pilha:
            nome, addr, bnome, _ = frames[fid]
            cadeia = expandidos.get(addr) if bnome == alvo else None
            if cadeia:
                nomes.extend(f for f, _ in cadeia)
                linha_folha = cadeia[-1][1]
            else:
                nomes.append(sem_parametros(nome).replace(";", ":"))
                linha_folha = ""
        amostras.append((nomes, n, linha_folha))
    processar(a, amostras)


def processar(a, amostras):
    """amostras: lista de (nomes raiz->folha, contagem, 'arquivo:linha' da folha)."""
    final = collections.Counter()
    proprio_funcao = collections.Counter()
    proprio_linha = collections.Counter()
    inclusivo = collections.Counter()
    total = 0
    for nomes, n, linha_folha in amostras:
        if a.raiz:
            if a.raiz not in nomes:
                continue
            nomes = nomes[nomes.index(a.raiz):]
        if not a.manter_recursao:
            # Dobra ciclos, não só repetições seguidas: a recursão da busca
            # alterna pesquisa;pesquisa_rapida;pesquisa;pesquisa_rapida;...
            # Quando uma função reaparece, a pilha volta à primeira ocorrência,
            # e cada função vira um bloco só no flamegraph.
            dobrados, posicao = [], {}
            for f in nomes:
                if f in posicao:
                    for g in dobrados[posicao[f] + 1:]:
                        del posicao[g]
                    del dobrados[posicao[f] + 1:]
                else:
                    posicao[f] = len(dobrados)
                    dobrados.append(f)
            nomes = dobrados
        final[";".join(nomes)] += n
        proprio_funcao[nomes[-1]] += n
        for f in set(nomes):
            inclusivo[f] += n
        if linha_folha:
            proprio_linha["%s  (%s)" % (linha_folha, nomes[-1])] += n
        total += n

    for pilha, n in final.most_common():
        print("%s %d" % (pilha, n))

    if total == 0:
        print("aviso: nenhuma amostra%s" % (" passa por " + a.raiz if a.raiz else ""), file=sys.stderr)
        return
    if a.resumo:
        with open(a.resumo, "w") as r:
            r.write("Amostras: %d%s\n\n" % (
                total, ", raiz %s" % a.raiz if a.raiz else ""))
            r.write("Tempo próprio por função (inlinadas separadas):\n")
            for f, n in proprio_funcao.most_common(a.top):
                r.write("  %5.1f%%  %s\n" % (100.0 * n / total, f))
            r.write("\nTempo inclusivo (a função e o que ela chama):\n")
            for f, n in inclusivo.most_common(a.top):
                r.write("  %5.1f%%  %s\n" % (100.0 * n / total, f))
            if proprio_linha:
                r.write("\nTempo próprio por linha:\n")
                for f, n in proprio_linha.most_common(a.top):
                    r.write("  %5.1f%%  %s\n" % (100.0 * n / total, f))


if __name__ == "__main__":
    main()
