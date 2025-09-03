#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <windows.h>

#include "fat8.h"


//----------------------Disky (prvni ukol)

void drv_manufacture(const char* file, LONG size) {   // vytvori novy disk a zkontroluje zda byl vytvoren
    HANDLE fileHandle = CreateFile(file, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
    if (fileHandle == INVALID_HANDLE_VALUE) {
        perror("File creation error");
    }

    SetFilePointer(fileHandle, size * BLOCK_SIZE, NULL, FILE_BEGIN);
    SetEndOfFile(fileHandle);
    CloseHandle(fileHandle);
}

Drive* drv_open(const char* file) {  // otevre vytvorený disk, inicializuje ho a namapuje ho do pameti a vrati drive strukturu
    Drive* drive = (Drive*)malloc(sizeof(Drive));  //alokace pameti pro strukturu
    if (drive == NULL) {
        perror("Memory allocation error");
        return NULL;
    }

    drive->file = strdup(file);   //nacte do struktury nazev souboru
    if (drive->file == NULL) {
        perror("Name of file loading error");
        free(drive);
        return NULL;
    }

    HANDLE fileHandle = CreateFile(drive->file, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); //vytvori handle na soubor pro ctení a zapis a da jej do struktury
    if (fileHandle == INVALID_HANDLE_VALUE) {
        perror("File opening error");
        free(fileHandle);
        free(drive);
        return NULL;
    }

    drive->size = GetFileSize(fileHandle, NULL); //ulozi do struktury velikost disku
    if (drive->size == INVALID_FILE_SIZE) {
        perror("GetFileSize error");
        CloseHandle(fileHandle);
        free(drive->file);
        free(drive);
        return NULL;
    }

    HANDLE memFileHandle = CreateFileMapping(fileHandle, NULL, PAGE_READWRITE, 0, drive->size, NULL); //vytvori handle pro mapovani do pameti pro ctení a zapis a da jej do struktury
    if (memFileHandle == NULL) {
        perror("File mapping error");
        CloseHandle(fileHandle);
        free(drive->file);
        free(drive);
        return NULL;
    }

    drive->data = (char*)MapViewOfFile(memFileHandle, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0, drive->size); // namapuje soubor do pameti a vlozi odkaz na nej do struktury
    if (drive->data == NULL) {
        perror("Memory mapping error");
        CloseHandle(fileHandle);
        CloseHandle(memFileHandle);
        free(drive->file);
        free(drive);
        return NULL;
    }

    CloseHandle(fileHandle);
    CloseHandle(memFileHandle);
    return drive;
}

size_t drv_stat(Drive* drive) {   //vrati velikost disku
    return drive->size / BLOCK_SIZE;
}

char* drv_read(Drive* drive, size_t blockId) {  //precte data z disku na bloku zadaného vstupem
    if (blockId >= drive->size / BLOCK_SIZE) {
        perror("Block ID out of range\n");
        return NULL;
    }

    return drive->data + blockId * BLOCK_SIZE;
}

void drv_write(Drive* drive, size_t blockId, const char* data) {  //zapisee data do blocku
    if (blockId >= drive->size / BLOCK_SIZE) {
        perror("Block ID out of range\n");
        return;
    }

    size_t dataSize = strlen(data);
    if (dataSize > BLOCK_SIZE) {
        perror("Data size exceeds block size\n");
        return;
    }

    memcpy(drive->data + blockId * BLOCK_SIZE, data, dataSize);
    drive->data[blockId * BLOCK_SIZE + dataSize] = '\0';
}

void drv_close(Drive* drive) {  //ukonci praci s diskem a uvolni vsechny jeho prostredky
    UnmapViewOfFile(drive->data);
    free(drive->file);
    free(drive);
}

// ----------------------Souborový Systém  (druhý úkol)

void fs_format(Drive* drive){  //zformatuje disk pro pouziti souboroveho systemu

    if(drive == NULL){
        perror("Insert propper drive");
        return;
    }
    uint32_t BytesPerSec = 512;
    uint8_t  SecPerClus = 1;
    uint8_t  NumFATs = 1;
    uint8_t FATSize = 1;
    uint8_t RootClus = 2;
    uint8_t FATClus = 1;
    char SysName[] = "FAT8";
    uint8_t CountOfDataClusters = drv_stat(drive) - 2;

    memset(drive->data, 0, drive->size); //vynuluje disk kdyby na nem neco bylo
    memcpy(drive->data, &BytesPerSec, sizeof(BytesPerSec));
    memcpy(drive->data + 4, &SecPerClus, sizeof(SecPerClus));
    memcpy(drive->data + 5, &NumFATs, sizeof(NumFATs));
    memcpy(drive->data + 6, &FATSize, sizeof(FATSize));
    memcpy(drive->data + 7, &FATClus, sizeof(FATClus));
    memcpy(drive->data + 8, &RootClus, sizeof(RootClus));
    memcpy(drive->data + 9, &CountOfDataClusters, sizeof(CountOfDataClusters));
    memcpy(drive->data + 10, SysName, strlen(SysName));

    drive->data[BLOCK_SIZE] = 0xF8;   //oznaceni ze FAT tabulka se nachazi na hard disku;

}

fat8_fs* fs_open(Drive* drive){
    if(drive == NULL){
        perror("Insert propper drive");
        return NULL;
    }
    fat8_fs* filesys = (fat8_fs*)malloc(sizeof(fat8_fs));
    if(filesys == NULL){
        perror("Error while alocating memory");
        free(filesys);
        return NULL;
    }

    filesys->Drive = drive;

    // cteni hodnot z disku a ukladani do struktury filesys
    memcpy(&filesys->BytesPerSec, drive->data, sizeof(filesys->BytesPerSec));
    memcpy(&filesys->SecPerClus, drive->data + 4, sizeof(filesys->SecPerClus));
    memcpy(&filesys->NumFATs, drive->data + 5, sizeof(filesys->NumFATs));
    memcpy(&filesys->FATSize, drive->data + 6, sizeof(filesys->FATSize));
    memcpy(&filesys->FATClus, drive->data + 7, sizeof(filesys->FATClus));
    memcpy(&filesys->RootClus, drive->data + 8, sizeof(filesys->RootClus));
    memcpy(&filesys->CountOfDataClusters, drive->data + 9, sizeof(filesys->CountOfDataClusters));
    memcpy(&filesys->SysName, drive->data + 10, sizeof(filesys->SysName));
    filesys->FirstDataSector = 1 + filesys->NumFATs + 1 + 1;

    return filesys;
}

void fs_close(fat8_fs* fs){
    free(fs);
}

int getFirstFree(const char* str) { //ziska index prvniho volneho clusteru v FAT tabulce (je predana pouze FAT tabulka)
    // Projdeme kazdy znak v retezci dokud nenarazime na 0x00
    if(str == NULL){
        perror("FAT table wasnt inserted");
        return -1;
    }
    int i = 0;
    for (i; str[i] != 0x00; ++i) {
    }
    return i;
}



fat8_fd* file_open(fat8_fs* fs, const char* filename){
    if(fs == NULL){
        perror("filesystem wasnt inserted");
        return NULL;
    }
    fat8_fd* fileDesc = (fat8_fd*)malloc(sizeof(fat8_fd));
    if(fileDesc == NULL){
        perror("Error while alocating memory");
    }
    fileDesc->fs = fs;
    const char* rootdir = drv_read(fs->Drive, fs->RootClus); //precte adresar pro prochazeni

    char tmp_file[12];
    for(int i = 0; i < fs->BytesPerSec; i+= DIR_ENTRY_SIZE){//hledani zda soubor existuje
        memcpy(tmp_file, rootdir + i, 11);
        if(strcmp(tmp_file, filename) == 0){
            fileDesc->fileOffset = 0;
            memcpy(&fileDesc->fileName, filename, 11); // Kopírování názvu souboru do struktury
            fileDesc->fileName[12] = '\0';
            memcpy(&fileDesc->firstCluster, rootdir + i + 11, sizeof(fileDesc->firstCluster));
            memcpy(&fileDesc->fileSize, rootdir + i + 11 + 1, sizeof(fileDesc->fileSize));
            return fileDesc;  //vraceni struktury souboru nactene z adresare
        }
    }
    //vytvoreni noveho souboru

    fat8_dir_entry* newDirEntry = (fat8_dir_entry*)malloc(sizeof(fat8_dir_entry));
    if(newDirEntry == NULL){
        perror("error while creating new directory entry");
        free(newDirEntry);
        return NULL;
    }
    memset(newDirEntry->fileName, 0, sizeof(newDirEntry->fileName)); // Inicializace mista pro nazev souboru
    strncpy(newDirEntry->fileName, filename, sizeof(newDirEntry->fileName)); // Zkopirovani nazvu souboru
    newDirEntry->fileSize = BLOCK_SIZE;     //pocatecni velikost 1 clusteru
    newDirEntry->fstCluster = getFirstFree(drv_read(fs->Drive, fs->FATClus)); //prirazeni prvniho volneho clusteru pro zapis dat
    fs->Drive->data[BLOCK_SIZE + getFirstFree(drv_read(fs->Drive, fs->FATClus))] = OCUPIED; // oznaceni obsazeneho clusteru v FAT tabulce

    for (int i = 0; i < fs->BytesPerSec; i += DIR_ENTRY_SIZE) {
        if (rootdir[i] == 0x00 || (unsigned char)rootdir[i] == DELETED) {  //hledani volneho mista v adresari (unsigned char je pouzit pro spravnou kontrolu 0xE5 znaku)
            char* rootdir_nonconst = (char*)rootdir; //docasna nekonzistentni kopie rootdirectory která se pouzije na zapis
            memcpy(rootdir_nonconst + i, newDirEntry->fileName, sizeof(newDirEntry->fileName));
            memcpy(rootdir_nonconst + i + 11, &newDirEntry->fstCluster, sizeof(newDirEntry->fstCluster));
            memcpy(rootdir_nonconst + i + 11 + 1, &newDirEntry->fileSize, sizeof(newDirEntry->fileSize));
            drv_write(fs->Drive, fs->RootClus, rootdir_nonconst);  //ulozeni nove vlozenych dat do adresare

            free(newDirEntry);

            fileDesc->fileOffset = 0;
            memcpy(fileDesc->fileName, newDirEntry->fileName, sizeof(newDirEntry->fileName));
            fileDesc->fileName[12] = '\0';
            memcpy(&fileDesc->firstCluster, rootdir + i + 11, sizeof(fileDesc->firstCluster));
            memcpy(&fileDesc->fileSize, rootdir + i + 11 + 1, sizeof(fileDesc->fileSize));

            return fileDesc;
        }
    }

    // uvolneni pameti pokud adresar byl plny
    free(newDirEntry);
    perror("Cannot add new file, directory must be full.");
    return NULL;

}


void file_truncate(fat8_fd* fd, uint16_t size){   //zmensi/zvetsi velikost souboru podle porovnáni size vstupu a velikosti souboru
    if(fd->fileSize == size){//pokud je velikost na vstupu stejna tak se nic nezmeni
        return;
    }
    if(fd->fileSize < size){ //zvetseni souboru
        fd_lenghten(fd, size);
    }else{ //zkraceni souboru
        fd_shorten(fd, size);
    }
}

void fd_lenghten(fat8_fd* file, uint16_t size){  //zvetsi velikost souboru na velikost size a priradi mu dostatecne mnozstvi clusteru
    char* FATtable = drv_read(file->fs->Drive, file->fs->FATClus); //nacteni FAT tabulky
    if(FATtable == NULL){
        perror("Failed to read table.");
        return;
    }

    int newClusterCount = size / file->fs->BytesPerSec;
    if((size % file->fs->BytesPerSec) != 0){
        newClusterCount++;
    }
    int currentCluster = file->firstCluster;
    int nextCluster;
    for(int i = 1; i < newClusterCount; i++){  //prochazeni FAT tabulky a alokovani clusteru potrebnych pro novou velikost souboru
        nextCluster = getFirstFree(FATtable);
        FATtable[currentCluster] = nextCluster;
        FATtable[nextCluster] = OCUPIED;
        currentCluster = nextCluster;
    }
    drv_write(file->fs->Drive, file->fs->FATClus, FATtable);  // zapsani upravene FAT tabulky
    int newbytes = size - file->fileSize;  //vypocet bytu co se maji vynulovat
    uint16_t fileoffset = file->fileOffset;  //
    file->fileOffset = file->fileSize;
    file->fileSize = size;  // upraveni velikosti souboru v strukture
    file_write_zero(file, newbytes);

    file->fileOffset = fileoffset;
    dir_update(file);


}

void fd_shorten(fat8_fd* file, uint16_t size){ //zkrati velikost souboru na velikost size, a uvolni jeho clustery
    char* FATtable = drv_read(file->fs->Drive, file->fs->FATClus); //nacteni FAT tabulky
    if(FATtable == NULL){
        perror("Failed to read table.");
        return;
    }
    int oldClusterCount = file->fileSize / file->fs->BytesPerSec;   //vypocet poctu clusteru kolik zabira aktualne soubor
    if((file->fileSize % file->fs->BytesPerSec) != 0){
        oldClusterCount++;
    }
    int newClusterCount = size / file->fs->BytesPerSec;  // novy pocet clusteru ktery ma zabirat
    if((size % file->fs->BytesPerSec) != 0){
        newClusterCount++;
    }
    int clusterCount = 1;
    int currentCluster = file->firstCluster;
    int nextCluster = FATtable[currentCluster];
    while(clusterCount <= oldClusterCount){  // prochazime clustery souboru dokud nedojdeme na posledni potrebny, ten nastavime na koncovy (OCUPIED) a zbytek uvolnime.
        if(clusterCount == newClusterCount){
            FATtable[currentCluster] = OCUPIED;
        }
        if(clusterCount > newClusterCount){
            FATtable[currentCluster] = 0x00;
        }
        currentCluster = nextCluster;
        nextCluster = FATtable[currentCluster];
        clusterCount++;
    }
    drv_write(file->fs->Drive, file->fs->FATClus, FATtable); // zapis upravene FAT tabulky
    file->fileSize = size;   // upraveni velikosti souboru v strukture
    dir_update(file);

}

void dir_update(fat8_fd* file){   // upravi data o souboru v adresari
    char* Directory = drv_read(file->fs->Drive, file->fs->RootClus);
    char tmp_file[11];
    for(int i = 0; i < file->fs->BytesPerSec; i+= DIR_ENTRY_SIZE){ //nalezeni souboru v adresari
        memcpy(tmp_file, Directory + i, 11);
        tmp_file[11] = '\0';
        if(strcmp(tmp_file, file->fileName) == 0){
            memcpy(Directory + i + 11 + 1, &file->fileSize, sizeof(file->fileSize));  // prepsani velikosti souboru v adresari
            drv_write(file->fs->Drive, file->fs->RootClus, Directory);  // aktualizace adresare
            return;
        }
    }
}

void file_seek(fat8_fd* file, uint16_t position){ //nastavi offset souboru na position
    if(position > file->fileSize){
        perror("position cannot be higher than size of file");
    }
    file->fileOffset = position;
}

uint16_t file_stat(fat8_fd* file){ //vrati velikost souboru
    return file->fileSize;
}

uint16_t file_tell(fat8_fd* file){ //vrati aktualni pozici v souboru
    return file->fileOffset;
}

void file_write(fat8_fd* file, const char* data) {  //zapise do souboru data od aktualni pozice v souboru, v pripade potreby je soubor zvetsen
    if(file == NULL || data == NULL) {
        perror("incorrect input");
        return;
    }

    uint16_t dataLength = strlen(data);
    uint16_t remainingData = dataLength; // delka zbyvajicich dat k zapisu


    if (dataLength > (file_stat(file) - file_tell(file))) { // pokud je soubor mensi nez data co se maji zapsat tak se adekvatne rozsiri
        file_truncate(file, dataLength + file_tell(file));
    }

    uint8_t currentCluster = file->firstCluster; //nastaveni clusteru na kterem se zacina (vzdy prvni)
    if(file->fileOffset > file->fs->BytesPerSec){ //nastaveni currentCluster pokud je offset vetsi nez 1 cluster
        int clusterOffSet = file_tell(file) / file->fs->BytesPerSec;
        for(int i = 0; i < clusterOffSet; i++){
            currentCluster = getNextCluster(drv_read(file->fs->Drive, file->fs->FATClus),currentCluster); //z FAT tabulky vrati adresu dalsiho clusteru souboru
        }
    }


    while (remainingData > 0) { //provadi se dokud nedojdou data
        uint16_t offsetInCluster = file_tell(file) %  file->fs->BytesPerSec; // offset v ramci aktualniho clusteru

        uint16_t writableDataInCluster =  file->fs->BytesPerSec - offsetInCluster; // kolik dat muzeme zapsat do aktualniho clusteru
        uint16_t dataToWrite = remainingData < writableDataInCluster ? remainingData : writableDataInCluster;  // velikost dat ktera zapiseme
        char* clusterData = drv_read(file->fs->Drive, currentCluster + file->fs->FirstDataSector );// cteni obsahu aktualniho clusteru

        strncpy(clusterData + offsetInCluster, data, dataToWrite);
        drv_write(file->fs->Drive,currentCluster  + file->fs->FirstDataSector , clusterData);// zapis dat do aktualniho clusteru

        remainingData -= dataToWrite;
        data += dataToWrite;
        file->fileOffset += dataToWrite;

        if (remainingData > 0) {
            currentCluster = getNextCluster(drv_read(file->fs->Drive, file->fs->FATClus),currentCluster); // presuneme se na dalsi cluster
        }
    }
}

void file_write_zero(fat8_fd* file, uint16_t dataLength) { // chova se stejne jako file_write, ale je vyuzit na vynulovani nove alokovaneho mista pro soubor po truncate zvetseni
    if (file == NULL) {
        perror("incorrect input");
        return;
    }

    uint16_t remainingData = dataLength;

    if (dataLength > (file_stat(file) - file_tell(file))) {
        file_truncate(file, dataLength + file_tell(file));
    }

    uint8_t currentCluster = file->firstCluster;

    if (file->fileOffset > file->fs->BytesPerSec) {
        int clusterOffset = file_tell(file) / file->fs->BytesPerSec;
        for (int i = 0; i < clusterOffset; i++) {
            currentCluster = getNextCluster(drv_read(file->fs->Drive, file->fs->FATClus), currentCluster);
        }
    }

    while (remainingData > 0) {
        uint16_t offsetInCluster = file_tell(file) % file->fs->BytesPerSec;
        uint16_t writableDataInCluster = file->fs->BytesPerSec - offsetInCluster;
        uint16_t dataToWrite = remainingData < writableDataInCluster ? remainingData : writableDataInCluster;

        char* clusterData = drv_read(file->fs->Drive, currentCluster + file->fs->FirstDataSector);
        memset(clusterData + offsetInCluster, 0, dataToWrite); // vynulovani dat v ramci aktualniho clusteru
        drv_write(file->fs->Drive, currentCluster + file->fs->FirstDataSector, clusterData); // vraceni dat do disku

        remainingData -= dataToWrite;
        file->fileOffset += dataToWrite;

        if (remainingData > 0) {
            currentCluster = getNextCluster(drv_read(file->fs->Drive, file->fs->FATClus), currentCluster);
        }
    }
}

const char* file_read(fat8_fd* file, uint16_t size) { //precte data velikosti size z souboru
    if (file == NULL) {
        perror("Incorrect input file");
        return NULL;
    }

    char* outputData = (char*)malloc(size);  // alokace bufferu pro vystup
    if (outputData == NULL) {
        perror("Error during allocating memory for buffer");
        return NULL;
    }

    uint16_t bytesRead = 0;
    uint8_t currentCluster = file->firstCluster; // nastaveni clusteru, na kterem zaciname (vzdy první)


    if (file->fileOffset > file->fs->BytesPerSec) {// nastavení currentCluster, pokud je offset vetsi nez velikost jednoho clusteru
        int clusterOffset = file->fileOffset / file->fs->BytesPerSec;
        for (int i = 0; i < clusterOffset; i++) {
            currentCluster = getNextCluster(drv_read(file->fs->Drive, file->fs->FATClus), currentCluster);
        }
    }

    while (bytesRead < size) {
        char* clusterData = drv_read(file->fs->Drive, currentCluster + file->fs->FirstDataSector); // cteni dat z aktualniho clusteru
        if (clusterData == NULL) {
            perror("Error reading cluster data.");
            free(outputData); // uvolneni bufferu pri chybe
            return NULL;
        }


        uint16_t bytesToRead = size - bytesRead; // pocet bytu co muzeme precist
        if (bytesToRead > file->fs->BytesPerSec) {
            bytesToRead = file->fs->BytesPerSec;
        }


        memcpy(outputData + bytesRead, clusterData, bytesToRead);// kopirovani dat z aktualniho clusteru do vystupniho bufferu
        bytesRead += bytesToRead;

        // Aktualizace clusteru
        currentCluster = getNextCluster(drv_read(file->fs->Drive, file->fs->FATClus), currentCluster);
        if (currentCluster == -1) {
            break; // Dosáhli jsme konce souboru
        }
    }
    file->fileOffset += bytesRead;
    outputData[bytesRead] = '\0';
    return outputData;
}


int getNextCluster(const char* FATtable ,int clusterID){
    if(FATtable[clusterID] != OCUPIED){
        return FATtable[clusterID];
    }else{
    return -1;
    }
}

void file_close(fat8_fd* fd){
    free(fd);
}

void file_delete(fat8_fs* fs, const char* fileName){ //smaze soubor z adresare a uvolni jeho clustery
    char* Directory = drv_read(fs->Drive, fs->RootClus);
    if(Directory == NULL){
        perror("Error during reading directory");
        return;
    }
    char* FATtable = drv_read(fs->Drive, fs->FATClus);
    if(Directory == NULL){
        perror("Error during reading FAT table");
        return;
    }
    char tmp_file[11];
    for(int i = 0; i < fs->BytesPerSec; i+= DIR_ENTRY_SIZE){ //nalezeni souboru v adresari
        memcpy(tmp_file, Directory + i, 11);
        if(strcmp(tmp_file, fileName) == 0){
            Directory[i] = DELETED;  // smazani zaznamu v Directory
            drv_write(fs->Drive, fs->RootClus, Directory);  // aktualizace adresare
            int currentClus = 0;
            int nextClus = 0;
            memcpy(&currentClus, Directory + i + 11, sizeof(uint8_t));
            while(currentClus != -1){
                nextClus = getNextCluster(FATtable, currentClus);
                FATtable[currentClus] = 0x00;
                currentClus = nextClus;
            }
            drv_write(fs->Drive, fs->FATClus, FATtable);
            return;
        }
    }
}

char** file_readdir(fat8_fs* fs){
    const char* Directory = drv_read(fs->Drive, fs->RootClus);
    if(Directory == NULL){
        perror("problem reading directory");
        return NULL;
    }
    char** files = NULL;
    int filecount = 0;
    for(int i = 0; i < fs->BytesPerSec; i+= DIR_ENTRY_SIZE){ //prochazeni adresare
        char* file_name = (char*)malloc(12);
        if(file_name == NULL){
            perror("Error during memory allocation");
            for(int j = 0; j < filecount; j++){ // Uvolni pamet pro vsechny jiz naalokovane soubory
                free(files[j]);
            }
            free(files);
            return NULL;
        }
        memcpy(file_name, Directory + i, 11);
        file_name[11] = '\0';
        if(file_name[0] != DELETED && file_name[0] != 0x00){
            char* copy = strdup(file_name);
            if(copy == NULL){
                perror("Error during memory allocation");
                for(int j = 0; j < filecount; j++){ // Uvolnit pamet pro vsechny jiz naalokovane soubory
                    free(files[j]);
                }
                free(files);
                free(file_name);
                return NULL;
            }
            files = realloc(files, (filecount + 1) * sizeof(char*));
            if(files == NULL){
                perror("Error during reallocating memory");
                for(int j = 0; j < filecount; j++){ // Uvolni pamet pro vsechny jiz naalokovane soubory
                    free(files[j]);
                }
                free(files);
                free(file_name);
                free(copy);
                return NULL;
            }
            files[filecount] = copy;
            filecount++;
        }
        else {
            free(file_name); // Uvolnit paměť pro neplatné položky
        }
    }
    return files;
}


int main() {

    drv_manufacture("disk.bin", 200);


    Drive* drive = drv_open("disk.bin");
    if (drive == NULL) {
        fprintf(stderr, "Disk opening failed\n");
        return GetLastError();
    }
    /*
    size_t diskSize = drv_stat(drive);
    //printf("Disk size: %zu blocks\n", diskSize);
    // testovaci data pro zapis
    const char* test_data = "TestovaciData1234567890";
    const char* test_data2 = "123456789abcdefh123456789abcdefh123456789abcdefh123456789abcdefh123456789abcdefh123456789abcdefh123456789abcdefh123456789abcdefh123456789abcdefh1234567defh123456789abcdefh123456789abcdefh123456789abcdefh123456789abcdefh123456789abcdefh123456789abcdefh123456789abcdefh123456789abcdefh123456789abcdefh123456789abcdefh123456789abcdefh123456789abcdefh123456789abcdefh123456789abcdefh123456789abcdefh123456789abcdefh123456789abcdef";
    const char* prepis = "kratsi prepsana data1";

    // zapis dat do disku
    size_t blockId = 0;
    drv_write(drive, blockId, test_data); // zapis na blok s ID 0
    //printf("Data written to block %zu\n", blockId);

    size_t blockId2= 1;
    drv_write(drive, 2, "nahodny text na zapsani");
    drv_write(drive, blockId2, test_data2);
    drv_write(drive, blockId, prepis);


    // cteni dat z disku
    char* read_data = drv_read(drive, blockId2);
    if (read_data != NULL) {
        printf("Data read from block %zu: %s\n", blockId2, read_data);
    }
    char* read_data2 = drv_read(drive, blockId);
    if (read_data != NULL) {
        printf("Data read from block %zu: %s\n", blockId, read_data2);
    }
    char* read_data3 = drv_read(drive, 2);
    if (read_data3 != NULL) {
        printf("Data read from block %zu: %s\n", 2, read_data3);
    }*/


    //vytvoreni novych souboru v systemu a nasledny zapis do souboru, prepis (vyuziti vynulovani u truncate rozsireni), a nasledne cteni.
    fs_format(drive);
    printf("vytvareni novych souboru \n");
    fat8_fs* filesys = fs_open(drive);
    file_open(filesys, "newfile.txt");
    file_open(filesys, "awfile2.txt");
    file_open(filesys, "test.txt");

    /*
    printf("Otevreni souboru a zapis do nej \n");
    fat8_fd* soubor = file_open(filesys, "awfile2.txt");
    printf("Velikost souboru: %i \n", file_stat(soubor));
    file_truncate(soubor, 500);
    printf("Velikost souboru: %i \n", file_stat(soubor));
    file_write(soubor, "Ahoj");
    file_write(soubor, " Svete");
    file_write(soubor, " Toto je delsi text ktery ale bude premazan");
    file_truncate(soubor, 10);
    file_seek(soubor, 10);
    file_write(soubor, " 1Lorem ipsum dolor sit amet, consectetuer adipiscing elit. Aenean commodo ligula eget dolor. Aenean massa. Cum sociis natoque penatibus et magnis dis parturient montes, nascetur ridiculus mus. Donec quam felis, ultricies nec, pellentesque eu, pretium quis, sem. Nulla consequat massa quis enim. Donec pede justo, fringilla vel, aliquet nec, vulputate eget, arcu. In enim justo, rhoncus ut, imperdiet a, venenatis vitae, justo. Nullam dictum felis eu pede mollis pretium. Integer tincidunt. Cras dapibus. Vivamus e");
    file_seek(soubor, 0);
    printf("%s \n", file_read(soubor, 300));
    file_truncate(soubor ,450);
    file_seek(soubor, 450);
    file_truncate(soubor, 700);
    file_write(soubor, " Dalsi text");
    printf("\n %s \n", file_read(soubor, 512));
    file_close(soubor);*/


    /*printf("Mazani souboru a nasledny prepis novymi \n");
    // mazani souboru
    file_delete(filesys, "awfile2.txt");
    file_open(filesys, "testn.txt");
    file_delete(filesys, "newfile.txt");
    file_delete(filesys, "testn.txt");
    file_open(filesys, "dalsis.txt");
    file_open(filesys, "nwfile5.txt");
    fat8_fd* soubor2 = file_open(filesys,"test.txt");
    file_truncate(soubor2, 1600);

    printf("Vypis souboru z adresare \n");
    char** soubory = file_readdir(filesys);
    if(soubory != NULL){
        for(int i = 0; soubory[i] != NULL; i++){
            printf("Nazev souboru: %s \n", soubory[i]);
            free(soubory[i]);
        }
        free(soubory);
    }*/

    printf("Ukonceni prace s souborovym systemem a diskem");
    fs_close(filesys);
    drv_close(drive);

    return 0;
}
