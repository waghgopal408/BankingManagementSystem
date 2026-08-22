#ifndef ACCOUNT_REQUEST_H
#define ACCOUNT_REQUEST_H

#include <string>

class AccountRequest {
public:
    long requestId;
    int customerId;
    std::string requestedType;
    int branchId;
    std::string status;
    std::string requestedOn;
    int reviewedBy;

    AccountRequest(long id, int custId, const std::string& type, int branch,
                   const std::string& st, const std::string& reqOn, int reviewer)
        : requestId(id), customerId(custId), requestedType(type), branchId(branch),
          status(st), requestedOn(reqOn), reviewedBy(reviewer) {}
};

#endif
