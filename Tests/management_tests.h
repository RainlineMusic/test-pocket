#pragma once
#include "trial_tests.h"
#include "management_fixture.h"
inline void runManagementTests(const juce::String& product,const char* initialToken,const char* endedToken,const char* extendedToken,const char* revokedToken,const char* restoredToken){
 using namespace rainlinetrial;
 auto check=[](bool ok,const char* name){if(!ok){std::cerr<<"FAIL management: "<<name<<'\n';std::abort();}std::cout<<"PASS management: "<<name<<'\n';};
 auto parse=[&](const char* token){return verifyPermit(token,product,managementfixture::device,managementfixture::modulus,managementfixture::nonce);};
 const auto first=parse(initialToken),ended=parse(endedToken),extended=parse(extendedToken),revoked=parse(revokedToken),restored=parse(restoredToken);
 check(first.valid&&ended.valid&&extended.valid&&revoked.valid&&restored.valid,"PHP TR2 signatures accepted by C++");
 check(extended.modern&&extended.revision==2&&extended.end-first.end==604800,"signed extension retains original start and adds seven days");
 check(extended.lease-extended.issued==86400,"extended trial still has only 24 hours offline permission");
 check(!verifyPermit(extendedToken,product=="DuckPocket"?"ClipPocket":"DuckPocket",managementfixture::device,managementfixture::modulus).valid,"product isolation");
 check(!verifyPermit(extendedToken,product,"wrong-device",managementfixture::modulus).valid,"device isolation");
 check(!verifyPermit(extendedToken,product,managementfixture::device,managementfixture::modulus,juce::String::repeatedString("f",32)).valid,"fresh nonce is required");
 auto tampered=juce::String(extendedToken).replace("|active|2|","|active|5|");check(!verifyPermit(tampered,product,managementfixture::device,managementfixture::modulus).valid,"revision tampering rejected");
 check(permitFollows(first,ended)&&permitFollows(ended,extended),"expired permit can receive an authorized extension");
 check(permitFollows(extended,revoked)&&permitFollows(revoked,restored),"revocation and explicit restoration advance revisions");
 check(!permitFollows(revoked,extended)&&!permitFollows(restored,ended),"old revisions cannot restore a cancelled or extended trial");
 auto same=extended;same.end+=604800;check(!permitFollows(extended,same),"end date cannot change within the same revision");
 auto legacy=extended;legacy.modern=false;legacy.revision=0;check(!permitFollows(extended,legacy),"signed modern record cannot downgrade to legacy format");
 const auto directory=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("rainline-management-test",{},true);directory.createDirectory();
 {
  State state(directory,product,managementfixture::device,"https://example.invalid/api/v1/activate",managementfixture::modulus);
  check(StateTestAccess::accept(state,first)&&state.usable(),"initial permit works");
  check(StateTestAccess::naturalExpiryCheckDue(state),"natural expiry checks for admin extensions within five minutes");
  check(StateTestAccess::accept(state,ended)&&state.expired()&&!state.usable(),"expired permit stops processing");
  check(StateTestAccess::accept(state,extended)&&state.usable()&&!state.expired(),"admin extension restores processing after expiry");
  check(StateTestAccess::accept(state,revoked)&&!state.usable()&&state.expired(),"signed cancellation stops processing");
  check(!StateTestAccess::accept(state,extended)&&!state.usable(),"late old response cannot undo cancellation");
  check(StateTestAccess::accept(state,restored)&&state.usable(),"new admin revision restores cancelled trial");
 }
 directory.getChildFile("trial.used").replaceWithText(endedToken);
 {
  State state(directory,product,managementfixture::device,"https://example.invalid/api/v1/activate",managementfixture::modulus);
  check(state.hasStarted()&&StateTestAccess::loadedRevision(state)==4,"old terminal marker cannot override a newer restored state");
  state.setSuspended(true);state.onOpen();state.poll();check(!state.busy(),"paid licence still suppresses all trial checks");
 }
 directory.deleteRecursively();
}
