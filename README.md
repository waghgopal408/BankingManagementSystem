# BankingManagementSystem
C++, SQLite<br>
Visual Studio<br>
MVSC compiler<br><br>
cl main.cpp database\Database.cpp services\AuthenticationService.cpp services\BankingService.cpp ui\Menu.cpp sqlite3.c     
<br>or<br><br>
gcc -c sqlite3.c -o sqlite3.o  <br>
g++ main.cpp database\Database.cpp services\AuthenticationService.cpp services\BankingService.cpp ui\Menu.cpp sqlite3.o -o bank.exe
