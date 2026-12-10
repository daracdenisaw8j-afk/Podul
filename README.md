# Podul cu greutate limitata

## Parametrii variantei
- W = 6 tone – greutatea maxima admisa simultan pe pod.
- K = 5 – numarul maxim de masini obisnuite din sens opus care pot intra dupa ce o masina obisnuita a solicitat accesul si asteapta.
- P = 3 – numarul maxim de masini obisnuite din acelasi sens care pot depasi o masina obisnuita aflata in asteptare.

## Functionare si sincronizare
Podul permite circulatia simultana doar a masinilor care se deplaseaza in acelasi sens, cu conditia ca greutatea totala sa nu depaseasca W. Masinile din sensuri opuse nu pot ocupa podul simultan. O masina care a intrat pe pod isi termina traversarea inainte de eliberarea resurselor.

Ambulantele au prioritate fata de masinile obisnuite, indiferent de sens, cu respectarea regulilor privind sensul de circulatie si greutatea maxima.

Pentru evitarea infometarii, se aplica limitele K si P. Astfel, o masina obisnuita aflata in asteptare nu poate fi depasita de un numar nelimitat de masini din sens opus sau din acelasi sens.

Regula e este respectata deoarece masinile eligibile pot intra atunci cand sensul si greutatea permit acest lucru si nu exista o masina din sens opus in asteptare. Regulile K si P nu contrazic regula e, ci limiteaza numarul de depasiri permise. Dupa atingerea limitei corespunzatoare, masinile care ar produce o noua depasire sunt blocate pana cand masina aflata in asteptare poate intra.

## Implementare
- Linux: sincronizare folosind pthread_mutex si pthread_cond.
- Windows: sincronizare folosind mutex-uri si evenimente CreateEvent.
- In ambele implementari sunt create 50 de fire de executie, cu sensuri, greutati si momente de sosire variabile.
- Nu se foloseste asteptare activa (busy-waiting).

## Testare si loguri
Versiunile unfair.cpp demonstreaza comportamentul fara protectie impotriva infometarii. Scenariul 1 demonstreaza asteptarea unei masini din cauza sensului opus, iar scenariul 2 demonstreaza depasirea unei masini grele de catre masini mai usoare.

Logurile contin cate un eveniment pe linie, in formatul:
timestamp_us id_fir sens greutate tip eveniment greutate_pe_pod

Sunt inregistrate evenimentele REQ, ENTER si EXIT. Greutatea de pe pod este verificata dupa fiecare eveniment.
