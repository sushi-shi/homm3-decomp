/* The load picker lists every *.gm? under Games. Keep the harness's
 * snapshots there with a private suffix, leaving the real hot seat save
 * visible. In oracle.py, game_save() stages inputs with the same names. */
static const char* privateSnapshot(const char* name)
{
    size_t size = strlen(name);
    static char alias[MAX_PATH];
    if (size < 4 || strcmp(name + size - 4, ".gm1"))
        return name;
    if (size >= sizeof(alias))
        fail("snapshot name too long");
    strcpy(alias, name);
    strcpy(alias + size - 4, ".tmp");
    return alias;
}

/* The picker prints the selected file's last write time. Keep both
 * saves in the real list, with the same dates in each sandbox. */
static void setPickerDate(const char* name, WORD day)
{
    SYSTEMTIME when = {2026, 1, 0, day, 12, 34, 0, 0};
    FILETIME time;
    char path[MAX_PATH];
    HANDLE file;
    if (strlen(name) + 7 > sizeof(path) || strpbrk(name, "\\/:") || !SystemTimeToFileTime(&when, &time))
        fail("invalid menu save %s", name);
    strcpy(path, "Games\\");
    strcat(path, name);
    file = CreateFileA(path, FILE_WRITE_ATTRIBUTES, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE || !SetFileTime(file, NULL, NULL, &time))
        fail("cannot set the date of %s (%lu)", path, GetLastError());
    CloseHandle(file);
}

static void dateMenuSave(const char* name)
{
    /* SaveGame appends the number of human players to every .GM file. */
    const char* extension = strrchr(name, '.');
    char automatic[] = "AUTOSAVE.GM?";
    if (!extension || strncmp(extension, ".gm", 3) || extension[3] < '2' ||
        extension[3] > '8' || extension[4])
        fail("invalid hot seat save %s", name);
    automatic[sizeof(automatic) - 2] = extension[3];
    setPickerDate(automatic, 1);
    setPickerDate(name, 2);
}
