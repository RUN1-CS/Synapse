import migrate from "./migrate";

void migrate().catch((error: unknown) => {
  console.error(error);
  process.exitCode = 1;
});
