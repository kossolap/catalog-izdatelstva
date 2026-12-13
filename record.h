#ifndef RECORD_H
#define RECORD_H

#include <iosfwd>
#include <string>

using namespace std;

struct BookRecord
{
    int code;
    string title;
    string author;
    int blackAndWhitePages;
    int colorPages;
    int printRun;
};

void writeRecord(ostream& file, const BookRecord& book);
bool readRecord(istream& file, BookRecord& book);

#endif