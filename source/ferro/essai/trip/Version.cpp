// Le commit de la construction, donné par construire.sh ; à part, pour ne pas recompiler tout le jeu à chaque commit.
#ifndef TRIP_COMMIT
#define TRIP_COMMIT "inconnu"
#endif
extern const char* const kCommitTrip;
const char* const kCommitTrip = TRIP_COMMIT;
