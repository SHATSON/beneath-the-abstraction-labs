/* bank_seq.c (excerpt) - the same transfers, run one after the other: never hangs, still wrong */
    pthread_create(&t, NULL, a_to_b, NULL); pthread_join(t, NULL);   /* first thread finishes...  */
    pthread_create(&t, NULL, b_to_a, NULL); pthread_join(t, NULL);   /* ...before the second runs */
