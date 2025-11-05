I progetti pcb sono stati creati con KiCad 9.0

Ho lasciato, oltre alla versione finale del pcb, anche la versione (con errori) che ho effettivamente ordinato e ho usato nella torretta.

La correzione dal pcb stampato è: le resistenze di PullUp per la comunicazione I2C erano erroneamente collegati al GND invece che al 3v3, rendendole così PullDown.
   La comunicazione I2C non è compatibile con PullDown usando i pin come sink, rendendo impossibile l'uso della termocamera

La scheda è stata "salvata" evitando la traccia e collegando le resistenze a 3v3 tramite un cavetto.