common problems that should be solved by templates:

handling broken pipes 

allocating pipes 

closing ends of pipes 

sending messages (e.g how , in which format (text, binary)), reading and parsing them


additional comments:

2n_pipe, n+1pipe, simple_fifo, simple_pipe - use msg struct for communnication. New task -> simply change struct, don't need to worry about the sizeof it, etc.

simple_fifo_text.c, simple_pipe_text.c - similar to simple_fifo, simple_pipe, but msgs are arbiratry text (line of text) that needs to be handled and parsed. Assume we have something like MAX_MSG_SIZE.