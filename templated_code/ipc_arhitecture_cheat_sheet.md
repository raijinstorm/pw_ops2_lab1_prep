No. If we only include architectures that actually appeared in the tasks discussed, there are about **6 major patterns**.

````md
# IPC Patterns Actually Used In Our Tasks

## 1. Private parent -> child pipes

Used in:
- Card game (server -> player)
- Teacher -> student
- Dealer -> player
- Mothership -> node

```text
parent ──> child 0
parent ──> child 1
parent ──> child 2
````

Use when:

```text
message is targeted to a specific child
```

---

## 2. Shared children -> parent pipe

Used in:

* Teacher/students
* Roulette
* Winner announcement in My Ship Sails

```text
child 0 ─┐
child 1 ─┼──> shared pipe -> parent
child 2 ─┘
```

Use when:

```text
many processes independently send events
```

Messages must contain:

```text
PID / sender ID
```

---

## 3. Two pipes per child

Used in:

* Card game

```text
server ──> player 0
server <── player 0

server ──> player 1
server <── player 1
```

Use when:

```text
strict request-response
private communication
```

---

## 4. Hybrid (private down, shared up)

Used in:

* Teacher/students
* Roulette

```text
parent ──> child 0
parent ──> child 1
parent ──> child 2

child 0 ─┐
child 1 ─┼──> shared pipe -> parent
child 2 ─┘
```

Probably the most useful pattern in the labs.

---

## 5. Ring topology

Used in:

* My Ship Sails

```text
P0 ──> P1
↑      │
│      ↓
P3 <── P2
```

Each process keeps:

```text
read from left
write to right
```

---

## 6. Graph / Grid topology

Used in:

* Ant Colony
* Posix Expedition

Graph version:

```text
V0 ──> V1 ──> V3
│      ↑
↓      │
V2 ────┘
```

Grid version:

```text
      N
      ↑
W <-- P --> E
      ↓
      S
```

Pattern:

```text
one input pipe per node
write ends to neighbors
```

---

## FIFO Usage (appeared in tasks)

### External commands -> main process

Posix Expedition:

```text
terminal/program
      │
      ▼
    FIFO
      │
      ▼
mothership
```

### Reporting results

Ant Colony:

```text
destination node
       │
       ▼
     FIFO
       │
       ▼
     main
```

Use FIFO when:

```text
communication crosses process-family boundary
or task explicitly requires it
```

````

If I were preparing for an OS lab exam, I'd memorize only these:

```text
1. Two pipes per child
2. Private down + shared up
3. Ring
4. Graph/Grid
5. FIFO input
6. FIFO output
````

Everything we've discussed is basically a variation of one of those six.
