-- Classless Hero HC5, ruling 42A: the Hero (class 10, class mask 512) counts as a generic non-Death Knight class for
-- server mail. The Collector's Edition gift voucher mails (templates 14646-14651, 20938, 22888) are conditioned on
-- ServerMailCondition Class 1503 (every class but the Death Knight), which a Hero (512) fails. Add bit 512 to those
-- conditions (1503 | 512 = 2015). The Death Knight voucher (template 39713, Class 32) is unchanged.
UPDATE `mail_server_template_conditions` SET `conditionValue` = 2015 WHERE `conditionType` = 'Class' AND `conditionValue` = 1503;
