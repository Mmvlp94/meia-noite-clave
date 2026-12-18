# Meia Noite Clave (VST3)

Detector de tom da Meia Noite Produções. Coloque no master (ou num beat/sample) e ele mostra o tom e as notas que você pode usar para improvisar por cima.

- **Tom e escala:** detecta a tonalidade (maior ou menor) do áudio que entra, por cromagrama: FFT, picos de harmonia acima do ruído da bateria e correlação com perfis de tonalidade (Krumhansl-Kessler + Temperley) nas 24 tonalidades.
- **Notas para improvisar:** teclado de duas oitavas com as notas permitidas acesas e a lista com os graus. Escolha a escala: natural, pentatônica, blues, harmônica, dórico/mixolídio ou frígio/lídio. As notas do acorde do tom aparecem como "repouso".
- **Confiança e relativo:** mostra o quanto a detecção está segura e o tom relativo (mesmas notas), que é a dúvida mais comum.
- **Afinação da música:** estima se a música está fora do Lá 440 (sample desafinado) e já compensa na detecção.
- **Memória:** curta (5 s), média (15 s) ou longa (60 s). Travar segura o resultado; Zerar recomeça.

O plugin só mede: o áudio passa intacto, bit a bit. A análise roda numa thread separada, fora do áudio.

Parte da coleção de plugins Meia Noite, com o kit visual MNKit (pasta `MNKit`).

## Baixar

https://github.com/Mmvlp94/meia-noite-clave/releases/latest/download/MeiaNoiteClave-VST3-Windows.zip

## Instalar (Windows)

1. Extraia o zip. Dentro dele está a pasta `Meia Noite Clave.vst3`.
2. Copie essa pasta inteira para `C:\Program Files\Common Files\VST3`.
3. Na DAW, reescaneie os plugins. Ele aparece como analisador, em "Meia Noite Producoes".

## Dicas

- Precisa de harmonia (acordes, baixo, melodia). Só bateria não tem tom.
- Tom maior e seu relativo menor usam as mesmas notas: se a dúvida for essa, as notas para improvisar são as mesmas; muda só onde a música "repousa".

## Observações

- Este projeto usa o JUCE com licença AGPLv3, por isso o repositório precisa ser público. Para vender o plugin ou fechar o código, é preciso uma licença paga do JUCE.
- O plugin já inclui o runtime do Visual C++, então não precisa instalar nada extra no PC.
