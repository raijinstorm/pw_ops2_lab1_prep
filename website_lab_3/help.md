what is helpfull there for reusage / just my opinion about the code: 
 
## 1
ms sleep function is non standard as in other labs,don't very like it.

## 2
pipes allocated using malloc. 
Here we have N+1 pipes. Parent writes to each child own pipe, but all children write to shared Parent pipe.
FIFO is not used for communicating from children to parent (in some other labs apporach with FIFO was chosen for that)

child 1 ─┐
child 2 ─┼──> shared pipe ───> parent
child 3 ─┘

## 3
Sigalarm. Setting it, setting handler, deliberately NOT TEMP_FAILURE_RETRY: SIGALRM must interrupt some reads

## 4
interesting pack msg function 

we send binary data (4 ints). This function helps to pack data (our 4 int values) in msg. Looks helpfull, may be reused.