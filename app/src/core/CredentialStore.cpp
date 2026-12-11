#include "CredentialStore.h"

#include "Async.h"

#ifdef SYNAPSE_HAVE_KEYCHAIN
#include <qt6keychain/keychain.h>
#endif

namespace synapse {

Task<ICredentialStore::ReadResult> MemoryCredentialStore::read(const QString& key) {
    ReadResult r;
    if (!m_persistent) r.status = Status::Unavailable;
    else if (m_data.contains(key)) r = {Status::Ok, m_data.value(key)};
    return readyFuture(r);
}

Task<bool> MemoryCredentialStore::write(const QString& key, const QByteArray& data) {
    if (!m_persistent) return readyFuture(false);
    m_data.insert(key, data);
    return readyFuture(true);
}

Task<void> MemoryCredentialStore::remove(const QString& key) {
    m_data.remove(key);
    return readyFuture();
}

#ifdef SYNAPSE_HAVE_KEYCHAIN

namespace {

constexpr auto kService = "Synapse";

class KeychainStore : public ICredentialStore {
public:
    using ICredentialStore::ICredentialStore;

    Task<ReadResult> read(const QString& key) override {
        Deferred<ReadResult> d;
        auto* job = new QKeychain::ReadPasswordJob(QString::fromLatin1(kService), this);
        job->setAutoDelete(true);
        job->setKey(key);
        connect(job, &QKeychain::Job::finished, this, [d](QKeychain::Job* j) {
            auto* rj = static_cast<QKeychain::ReadPasswordJob*>(j);
            ReadResult r;
            switch (rj->error()) {
            case QKeychain::NoError:
                r = {Status::Ok, rj->binaryData()};
                break;
            case QKeychain::EntryNotFound:
                r.status = Status::NotFound;
                break;
            default:
                r.status = Status::Unavailable;
                break;
            }
            d.resolve(r);
        });
        job->start();
        return d.future();
    }

    Task<bool> write(const QString& key, const QByteArray& data) override {
        Deferred<bool> d;
        auto* job = new QKeychain::WritePasswordJob(QString::fromLatin1(kService), this);
        job->setAutoDelete(true);
        job->setKey(key);
        job->setBinaryData(data);
        connect(job, &QKeychain::Job::finished, this,
                [d](QKeychain::Job* j) { d.resolve(j->error() == QKeychain::NoError); });
        job->start();
        return d.future();
    }

    Task<void> remove(const QString& key) override {
        Deferred<void> d;
        auto* job = new QKeychain::DeletePasswordJob(QString::fromLatin1(kService), this);
        job->setAutoDelete(true);
        job->setKey(key);
        connect(job, &QKeychain::Job::finished, this, [d](QKeychain::Job*) { d.resolve(); });
        job->start();
        return d.future();
    }
};

}  // namespace

ICredentialStore* createSystemCredentialStore(QObject* parent) {
    return new KeychainStore(parent);
}

#else

ICredentialStore* createSystemCredentialStore(QObject* parent) {
    return new MemoryCredentialStore(/*persistent=*/false, parent);
}

#endif

}  // namespace synapse
