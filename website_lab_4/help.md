what is helpfull there for reusage / just my opinion about the code: 
 
## 1
create players functions. See it already 3rd time. Maybe should be moved to a template.


## 2
N+1 pipes, pipes are malloced

child 1 ─┐
child 2 ─┼──> shared pipe ───> parent
child 3 ─┘

## 3

## 4
msg is a struct. It is constructed as a struct and send like this. Probably this lets help to avoid having function that constructs messages and puts it into the buffer. Looks like a good approach to me. Still can't say that struct is always enough (FOR ipc with pipes do we always have fixed msg size ? Can we jsut have arbitrary len text or maybe with some limit but we don't know the size ahead of time ?)