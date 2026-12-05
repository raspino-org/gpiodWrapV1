## 📊 Performance & Benchmark

 gpiodWrap und gpioV2 sind darauf ausgelegt, maximale Performance bei minimalem Ressourcenverbrauch zu bieten.  
 Um die Zuverlässigkeit der Event-Verarbeitung zu demonstrieren, wurde ein Synthetischer Stress-Test unter hoher Systemlast (Gleichzeitige Generierung von Mockup-Interrupts und CPU-Last) auf drei extrem unterschiedlichen Hardware-Generationen durchgeführt.
 Benchmark-Ergebnisse (5 Sekunden Stress-Test)...  
 
---  

### 1. Übersicht: Pin 17 Durchschnitt & Jitter  
| Modell,Version |   Library   | Event-Anzahl | Ø Delta Pin 17 | Min Delta | Max Delta | Jitter (Spanne)          | 
|----------------|-------------|--------------|----------------|-----------|-----------|--------------------------|
| Raspberry Pi 5 | gpioV2      | 112          | "107 ms"       | 106 ms    | 110 ms    | 4 ms (nach Start 1–2 ms) |  
| Raspberry Pi 5 | gpiodWrap   | 112          | "107 ms"       | 106 ms    | 110 ms    | 4 ms (nach Start 1–2 ms) |  
| Raspberry Pi 3 | gpioV2      | 114          | "107 ms"       | 102 ms    | 109 ms    | 7 ms (nach Start 1 ms)   |  
| Raspberry Pi 3 | gpiodWrap   | 115          | "108 ms"       | 100 ms    | 110 ms    | 10 ms (nach Start 3 ms)  |  
| Raspberry Pi 1 | gpioV2      | 117          | "113 ms"       | 92 ms     | 160 ms    | 68 ms                    |  
| Raspberry Pi 1 | gpiodWrap   | 103          | "121 ms"       | 99 ms     | 179 ms    | 80 ms                    |  

**gpiodWrap 1.2.3  | gpioV2 1.0.0  

  
 Der arithmetische Mittelwert der gemessenen Abstände auf Pin 17 liegt bei ~100–106 ms je nach Taktung des Testgenerators.  
 Auf dem RPi 1 verliert der Single-Core durch CPU-Scheduling einzelne Interrupt-Events, wodurch der ermittelte Abstand im Schnitt höher ausfällt.  

---  

### 2. Jitter & Abweichungen aller Pins nach Modell**  

 **Raspberry Pi 5 (Quad-Core arm64, Debian 13 Trixie)**<br>
 Der Pi 5 zeigt ein extrem stabiles Timing. Die Unterschiede zwischen gpioV2 und gpiodWrap sind nahezu unbedeutend.
| Min                          | Max                               | Jitter          |
|------------------------------|-----------------------------------|-----------------|  
| Pin 17 (~100 ms): Min 106 ms | Max 108 ms (110 ms beim 1. Event) | Jitter: ±1 ms   | 
| Pin 27 (~200 ms): Min 202 ms | Max 204 ms (206 ms beim 1. Event) | Jitter: ±1 ms   |  
| Pin  2 (~300 ms): Min 308 ms | Max 310 ms (300 ms Ausreißer)     | Jitter: ±1 ms   |  
| Pin 18 (~400 ms): Min 404 ms | Max 407 ms (409 ms beim 1. Event) | Jitter: ±1,5 ms |  
| Pin 25 (~500 ms): Min 500 ms | Max 503 ms (505 ms beim 1. Event) | Jitter: ±1,5 ms |  
<br>
<br>
 **Raspberry Pi 3 (Quad-Core arm64, Debian 13 Trixie)**<br>
 Sehr präzises Timing, wobei gpiodWrap etwas näher an den exakten Soll-Intervallen (100/200/300/400/500 ms) liegt,  
 während gpioV2 einen minimalen festen Offset (+2–13 ms) hat, dafür aber noch konstanter läuft.    
<br>
<br>  

| gpioV2 | Ist Wert     | Jitter    |
|--------|--------------|-----------|
| Pin 17 | 102–103 ms   | 1 ms      |
| Pin 27 | 205–206 ms   | 1 ms      |
| Pin  2 | 307–309 ms   | 2 ms      |
| Pin 18 | 410–412 ms   | 2 ms      |
| Pin 25 | 513–514 ms   | 1 ms      |  
<br>  

| gpiodWrap | Ist Wert     | Jitter    |
|-----------|--------------|-----------|
| Pin 17    | 100–103 ms   | 3 ms      |
| Pin 27    | 200–205 ms   | 5 ms      |
| Pin  2    | 300–308 ms   | 8 ms      |
| Pin 18    | 400–410 ms   | 10 ms     |
| Pin 25    | 500–513 ms   | 13 ms     |
<br>  

**Raspberry Pi 1 (Single-Core ARMv6, Raspbian 11 Bullseye)**<br>
Auf dem Pi 1 schlägt das Kernel-Scheduling und Context-Switching der einkernigen CPU voll durch. Hier kommt es zu erheblichen Verzögerungen durch Thread-Konkurrenz.
<br>
<br>  

| gpioV2 | Ist Wert          | Jitter               |
|--------|-------------------|----------------------|
| Pin 17 | 92 ms bis 160 ms  | Jitter-Spanne: 68 ms |
| Pin 27 | 190 ms bis 270 ms | Jitter-Spanne: 80 ms |
| Pin  2 | 290 ms bis 366 ms | Jitter-Spanne: 76 ms |
| Pin 18 | 390 ms bis 480 ms | Jitter-Spanne: 90 ms |
| Pin 25 | 500 ms bis 580 ms | Jitter-Spanne: 80 ms |
<br>  

| gpiodWrap | Ist Wert          | Jitter                |
|-----------|-------------------|-----------------------|
| Pin 17    | 99 ms bis 179 ms  | Jitter-Spanne: 80 ms  |
| Pin 27    | 180 ms bis 259 ms | Jitter-Spanne: 79 ms  |
| Pin  2    | 299 ms bis 370 ms | Jitter-Spanne: 71 ms  |
| Pin 18    | 381 ms bis 469 ms | Jitter-Spanne: 88 ms  |
| Pin 25    | 489 ms bis 601 ms | Jitter-Spanne: 112 ms |
<br>
<br>  

## 💡 Fazit & Praxisnähe  

**Beide Verfahren extrem stark:**  
 Sowohl der direkte Zugriff via GPIO v2 Kernel-Interface (gpioV2) als auch der Wrapper um libgpiod (gpiodWrap) schlagen sich auf allen Pi-Generationen hervorragend und verarbeiten Events ohne spürbare Verluste. 
 <br><br>
**Zweites Leben für alte Hardware:**  
 Auch Betagte Single-Core-Kisten wie der Pi 1 arbeiten extrem stabil und können sich für viele kleine Projekte immer noch bewähren.