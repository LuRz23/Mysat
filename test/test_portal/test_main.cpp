#include <unity.h>

#include <cstring>
#include <string>

#include "portal.h"

using namespace cupola;

void setUp() {}
void tearDown() {}

static unsigned g_seed = 12345;
static unsigned fakeRandom() { return g_seed = g_seed * 1103515245u + 12345u; }

void test_name_and_password_have_the_announced_shape() {
  for (int draw = 0; draw < 500; draw++) {
    const PortalAccess access = makePortalAccess(fakeRandom);
    TEST_ASSERT_EQUAL(11, strlen(access.name));
    TEST_ASSERT_EQUAL(0, strncmp(access.name, "Cupola-", 7));
    TEST_ASSERT_EQUAL(4, strspn(access.name + 7, "0123456789ABCDEF"));
    // WPA2 veut 8 à 63 caractères : en dessous, l'objet n'aurait plus de réseau de réglage.
    TEST_ASSERT_EQUAL(14, strlen(access.password));
    for (int i = 0; i < 14; i++) {
      if (i == 4 || i == 9) TEST_ASSERT_EQUAL_CHAR('-', access.password[i]);
      else TEST_ASSERT_NOT_NULL(strchr("abcdefghjkmnpqrstuvwxyz23456789", access.password[i]));  // ni 0/o, ni 1/l/i
    }
  }
}

// Un téléphone garde le mot de passe d'un nom de réseau : les deux doivent changer ensemble.
void test_name_and_password_change_at_each_opening() {
  const PortalAccess first = makePortalAccess(fakeRandom), second = makePortalAccess(fakeRandom);
  TEST_ASSERT_TRUE(strcmp(first.name, second.name) != 0);
  TEST_ASSERT_TRUE(strcmp(first.password, second.password) != 0);
}

void test_qr_code_carries_the_password() {
  TEST_ASSERT_EQUAL_STRING("WIFI:T:WPA;S:Cupola-3F2A;P:kp7w-3nxa-9tqm;;",
                           wifiQrText("Cupola-3F2A", "kp7w-3nxa-9tqm").c_str());
}

void test_no_qr_code_for_an_open_network() {
  TEST_ASSERT_EQUAL_STRING("", wifiQrText("Cupola-3F2A", "").c_str());
  TEST_ASSERT_EQUAL_STRING("", wifiQrText("Cupola-3F2A", "1234567").c_str());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_name_and_password_have_the_announced_shape);
  RUN_TEST(test_name_and_password_change_at_each_opening);
  RUN_TEST(test_qr_code_carries_the_password);
  RUN_TEST(test_no_qr_code_for_an_open_network);
  return UNITY_END();
}
