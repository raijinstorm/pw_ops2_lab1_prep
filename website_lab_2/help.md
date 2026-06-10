what is helpfull there for reusage:
 
## 1
pattern of comunication through anonimous pipes. Server -> child (one pipe) + Child -> server (another pipe).

## 2
memorry for piped allocated dynamically + (1-d array of size N * 2) instead of:
1. static size array (with max size set)
2. 2-d array (with dimenstions of (N, 2))

## 3 
1. sending binary messages

2. handling of broken pipe by send_msg, recv_msg - generally those functions looks usefull, but I am not sure how to make them more general so I can easely change what is the message but not touch logic related to handling of broken pipes.

## 4
sigchild handler - why do we need it ? but maybe helpfull


