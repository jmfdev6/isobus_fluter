"""preparar_trator.py — adapta o trator CC0 para a cena da demo.

ORIGEM DO MODELO: "Low Poly Tractor", de rubikfish, licença CC0 1.0 (domínio público)
  https://rubikfish.itch.io/low-poly-tractor  (arquivo tractor_scaled.glb)

O original fica em ferramentas/originais/tractor_scaled.glb, sem mudança nenhuma, e este
script gera pacotes/cena/assets/tractor.glb. Ele não mexe em nenhum vértice, só na
hierarquia de nós e na cor:
  1. um nó raiz gira o modelo 90° em Y (a frente sai de -X e vai para +Z, como a cena
     espera) e o põe em escala de um trator médio (x1,6: ~3,8 m, roda traseira ~0,8 m);
  2. cada par de rodas ganha um pivô no centro do eixo ("rodas front" e "rodas back"),
     para girar e esterçar no lugar certo;
  3. a lataria (material TractorRed, que no original é laranja) fica vermelha.

    python3 ferramentas/preparar_trator.py
"""
import math
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
import glb  # noqa: E402

AQUI = pathlib.Path(__file__).parent
ORIGEM = AQUI / "originais" / "tractor_scaled.glb"
DESTINO = AQUI.parent / "pacotes" / "cena" / "assets" / "tractor.glb"
ESCALA = 1.6


def limites(doc, no):
    """Caixa (min, max) da malha de um nó, nas coordenadas do modelo."""
    mn, mx = [math.inf] * 3, [-math.inf] * 3
    for p in doc["meshes"][doc["nodes"][no]["mesh"]]["primitives"]:
        a = doc["accessors"][p["attributes"]["POSITION"]]
        mn = [min(x, y) for x, y in zip(mn, a["min"])]
        mx = [max(x, y) for x, y in zip(mx, a["max"])]
    return mn, mx


def main():
    doc, binario = glb.ler(ORIGEM)
    nos = doc["nodes"]
    indice = {n.get("name"): i for i, n in enumerate(nos)}
    raiz = doc["scenes"][doc.get("scene", 0)]["nodes"][0]  # "Engine", pai de tudo

    # 2. pivôs nas rodas: pivô no centro do eixo, a roda deslocada de volta por baixo dele
    for original, nome in (("frontwheels", "rodas front"), ("backwheels", "rodas back")):
        i = indice[original]
        mn, mx = limites(doc, i)
        centro = [(a + b) / 2 for a, b in zip(mn, mx)]
        nos[i]["translation"] = [-c for c in centro]
        nos.append({"name": nome, "translation": centro, "children": [i]})
        filhos = nos[raiz]["children"]
        filhos[filhos.index(i)] = len(nos) - 1

    # 1. a raiz nova: 90° em Y (-X vira +Z) e a escala
    s = math.sin(math.pi / 4)
    nos.append({"name": "trator", "rotation": [0, s, 0, s], "scale": [ESCALA] * 3, "children": [raiz]})
    doc["scenes"][doc.get("scene", 0)]["nodes"] = [len(nos) - 1]

    # 3. a lataria em vermelho
    for m in doc["materials"]:
        if m["name"] == "TractorRed":
            m["pbrMetallicRoughness"].update(baseColorFactor=[0.72, 0.05, 0.04, 1], metallicFactor=0.3, roughnessFactor=0.5)

    doc["asset"]["copyright"] = "Low Poly Tractor por rubikfish, CC0 1.0 (https://rubikfish.itch.io/low-poly-tractor)"
    DESTINO.parent.mkdir(parents=True, exist_ok=True)
    glb.escrever(DESTINO, doc, binario)
    print(f"{DESTINO} pronto")


if __name__ == "__main__":
    main()
