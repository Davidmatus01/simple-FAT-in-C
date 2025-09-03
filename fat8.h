#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#define BLOCK_SIZE 512
#define OCUPIED 0xFF
#define DELETED 0xE5
#define DIR_ENTRY_SIZE (11+1+2) //nazev souboru + ID prvniho clusteru + velikost souboru


//struktura pro 1. ukol
typedef struct {  //struktura reprezentující disk
    char* file;   // název souboru
    LONG size; // velikost disku (v bytech)
    char* data; // data souboru (odkaz na namapovaný soubor v paměti)
} Drive;

//struktury pro 2. ukol
typedef struct {
    Drive* Drive;  //disk na kterem soubory system je

    // Data ulozena na disku
    uint32_t  BytesPerSec; //byty na sektor (512 bytu)
    uint8_t  SecPerClus;   //Pocet sektoru na cluster (1)
    uint8_t  NumFATs;     //Pocet FAT tabulek (1)
    uint8_t FATSize;      //Pocet clusteru pro FAT tabulku (1)
    uint8_t RootClus;     //Cislo clusteru adresare
    uint8_t FATClus;      //Cislo clusteru FAT tabulky
    char SysName[5];         //nazev FAT souboru (bude vždy "FAT8")

    // Odvozena data
    uint16_t FirstDataSector;  //Prvni datovy sektor
    uint16_t DataSec;
    uint8_t  CountOfDataClusters;
} fat8_fs;

typedef struct  {
    // Data ulozena na disku
    char     fileName[12]; // nazev souboru
    uint8_t  fstCluster;  //prvni cluster souboru
    uint16_t fileSize;    //velikost souboru

} fat8_dir_entry;

typedef struct  {
    fat8_fs *fs;   //souborovy system
    char     fileName[12]; // nazev souboru
    uint16_t fileOffset; //aktualni pozice v souboru
    uint16_t fileSize;   //velikost souboru
    uint8_t  firstCluster;  //soucasny cluster
} fat8_fd;


//funkce s fatkama
void fs_format(Drive* drive);  //zformatuje disk drive a zapise do nej informace potrebne pro souborovy system
fat8_fs* fs_open(Drive* drive);  //z disku drive nahraje data o souborovem systemu a vrati strukturu pro praci s souborovym systemem
void fs_close(fat8_fs* filesystem);  // ukonci praci s souborovym systemem a uvolni prostredky s nim spojene
fat8_fd* file_open(fat8_fs* fs, const char* filename); //nacte soubor z souboroveho systemu pro cteni a zapis, pokud soubor neexistuje tak vytvori novy
int getFirstFree(const char* str); //ziska index prvniho volneho clusteru v FAT tabulce
void fd_truncate(fat8_fd* file, uint16_t size); //zvetsi/zmensi velikost souboru a prislusne upravi clustery
void fd_lenghten(fat8_fd* file, uint16_t size); //zvetsi velikost souboru a priradi mu clustery pokud je to potreba
void fd_shorten(fat8_fd* file, uint16_t size); //zvetsi velikost souboru a priradi mu clustery pokud je to potreba
void dir_update(fat8_fd* file); //aktualizuje data v adresari
void file_seek(fat8_fd* file, uint16_t position); // presune offset v souboru na position
uint16_t file_tell(fat8_fd* file); //vrati aktualni pozici v souboru
uint16_t file_stat(fat8_fd* file); //vrati velikost souboru
int getNextCluster(const char* FATtable ,int clusterID); //vrati ID dalsiho clusteru v poradi
void file_write(fat8_fd* file, const char* data); //zapise data do souboru
void file_close(fat8_fd* file); // ukonci praci se souborem a uvolni jeho prostredky
void file_delete(fat8_fs* fs, const char* filename); // smaze soubor v adresari a uvolni jeho pouzite clustery
char** file_readdir(fat8_fs* fs); // vrati seznam nazvu souboru v adresari
void file_write_zero(fat8_fd* file, uint16_t dataLength); // chova se stejne jako file_write, ale je vyuzit na vynulovani nove alokovaneho mista pro soubor po truncate zvetseni

//funkce s diskem
void drv_manufacture(const char* file, LONG size);  //vytvori disk s velikosti size bloku
Drive* drv_open(const char* file);  //otevre disk a namapuje jej do pameti
size_t drv_stat(Drive* drive);  //vrati velikost disku v blocich
char* drv_read(Drive* drive, size_t blockId);  //precte data z disku na bloku blockId
void drv_write(Drive* drive, size_t blockId, const char* data); //zapise data na disk na blok blockId
void drv_close(Drive* drive); //ukonci praci s diskem a uvolni jeho prostredky
