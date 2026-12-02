# Cabine ISOBUS em Flutter

Um app **Flutter** para Linux que entra na rede de um trator (**ISOBUS sobre CAN**), mostra a tela da plantadeira e controla as seções e a taxa de sementes. Tudo roda no seu computador, numa rede CAN virtual (`vcan0`): não precisa de trator nem de hardware.

Projeto que vai ser apresentado no **DevFest Cerrado Nortão 2026**, feito sobre a pilha aberta [AgIsoStack++](https://github.com/Open-Agriculture/AgIsoStack-plus-plus) (MIT).

![A cabine mostrando a tela da plantadeira](imagens/cabine.png)

## Quem conversa com quem

```mermaid
flowchart LR
    CAB["Cabine<br/>(app Flutter)"] <--> VCAN[("vcan0<br/>rede CAN virtual")]
    SIM["Simulador 3D<br/>(app Flutter, é o trator)"] <--> VCAN
    PL["Plantadeira<br/>(build/seeder)"] <--> VCAN
```

- O **simulador** é o trator: você dirige e ele anuncia a posição (GPS) e a velocidade na rede.
- A **plantadeira** manda a tela dela para a cabine e recebe as ordens de quanto plantar.
- A **cabine** desenha a tela da plantadeira e, pelo GPS, decide a taxa e liga ou corta cada seção.

Os dois apps Flutter falam com a rede pelo **Dart FFI**, chamando uma biblioteca C++ (`build/libagiso.so`) feita sobre a AgIsoStack++.

## Por onde começar

| Quero... | Vá para |
|---|---|
| rodar tudo, passo a passo | [Passo a passo](passo-a-passo.md) |
| resolver um erro | [Se der errado](problemas.md) |
| saber de onde veio cada parte do código | [Créditos e origem](creditos.md) |
