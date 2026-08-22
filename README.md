# BankingManagementSystem
C++, SQLite<br>
<br>
Add sqlite3.c and sqlite3.h in root folder<br>
Download link-https://www.sqlite.org/2026/sqlite-amalgamation-3530400.zip<br><br>
Visual Studio<br>
MVSC compiler<br><br>
cl main.cpp database\Database.cpp services\AuthenticationService.cpp services\BankingService.cpp ui\Menu.cpp sqlite3.c     
<br>or<br><br>
gcc -c sqlite3.c -o sqlite3.o  <br>
g++ main.cpp database\Database.cpp services\AuthenticationService.cpp services\BankingService.cpp ui\Menu.cpp sqlite3.o -o bank.exe
