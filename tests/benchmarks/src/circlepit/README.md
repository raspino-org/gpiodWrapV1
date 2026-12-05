## Extrem Hybrid-Delay (Sleep + Busy-Spin)

Wer schon mal versucht hat, 433/868-MHz-Funkprotokolle oder Bit-Banging über Linux-User-Space zu machen läuft genau in zwei Fallen.

### Reines usleep / sleep_for  
Der Linux-Scheduler hat Kontextwechsel-Latenzen. Ein sleep von 100 µs schläft ohne PREEMPT_RT-Kernel gerne mal 300 bis 500 µs lang. Der Funkempfänger versteht nur noch Kauderwelsch.

### Reines Busy-Spinning (while)  
Feuert die CPU-Last sofort auf 100 % auf einem Kern tödlich, wenn man längere Sync-Pulse (z.B. 2000 µs) senden muss.

### Hybrid für präzise Flanken
Wir lassen den Scheduler so lange wie es geht schlafen, wecken ihn frühzeitig (Jitter) und Spinnen den rest der Zeit weg.

### 💡 Fazit & Praxisnähe  
Die spin_radiopulse_us Funktion ist natürlich im normalem gebrauch nicht so CPU belastent wie es mit dem Test-Programm gezeigt wird, z.B. Funkprotokolle 8-10 Frame-Blöcke a 24bit (sync) 20 mal am Tag oder mehr machen sich kaum bemerkbar.