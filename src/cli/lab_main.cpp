#include "cli/commands.h"

int main(int argc, char **argv)
{
  return leadline::cli::dispatch(argc, argv, "leadline-lab", leadline::cli::labCommands());
}
