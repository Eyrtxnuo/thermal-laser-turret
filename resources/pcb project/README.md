I progetti pcb sono stati creati con KiCad 9.0

Le correzioni dal pcb stampato sono: 
 - le resistenze di PullUp per la comunicazione I2C erano erroneamente collegati al GND invece che al 3v3, rendendole così PullDown.
   La comunicazione I2C non è compatibile con PullDown usando i pin come sink, rendendo impossibile l'uso della termocamera